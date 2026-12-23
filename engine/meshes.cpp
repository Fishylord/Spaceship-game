#include "engine/meshes.h"
#include "base/files.h"

namespace ssg {

// The solid shape as triangles: the hull first, then every kind of turret. Three corners per triangle.
static void add_shape(std::vector<MeshVertex>& out, const HitShape& shape, u32 colour) {
    const auto small = [](float v) { return u32(u8(int8_t(std::round(v * 127)))); };
    for (const auto& t : shape.triangles()) {
        Vec3 n = cross(t.b - t.a, t.c - t.a);
        if (length(n) < 1e-9f) continue;
        n = normalized(n);
        const u32 packed = small(n.x) | small(n.y) << 8 | small(n.z) << 16 | std::min(t.zone, 127u) << 24;
        for (const Vec3& p : {t.a, t.b, t.c}) out.push_back({p, packed, colour, 0x00000099u | 26u << 8});
    }
}

void Meshes::upload(Mesh& mesh, const std::string& name, std::span<const std::byte> vertices, std::span<const std::byte> indices, nvrhi::ICommandList* cmd) {
    auto* d = gpu_.device();
    nvrhi::BufferDesc b;
    b.byteSize = vertices.size();
    b.debugName = "ship_" + name;
    b.isVertexBuffer = true;
    b.isAccelStructBuildInput = true;
    b.initialState = nvrhi::ResourceStates::VertexBuffer;
    b.keepInitialState = true;
    mesh.vertices = d->createBuffer(b);
    b.byteSize = indices.size();
    b.isVertexBuffer = false;
    b.isIndexBuffer = true;
    b.initialState = nvrhi::ResourceStates::IndexBuffer;
    mesh.indices = d->createBuffer(b);
    cmd->writeBuffer(mesh.vertices, vertices.data(), vertices.size());
    cmd->writeBuffer(mesh.indices, indices.data(), indices.size());
    for (Part& p : mesh.parts) {  // what shadow rays search
        nvrhi::rt::GeometryTriangles t;
        t.setIndexBuffer(mesh.indices).setIndexFormat(nvrhi::Format::R32_UINT).setIndexOffset(u64(p.first_index) * 4).setIndexCount(p.indices);
        t.setVertexBuffer(mesh.vertices).setVertexFormat(nvrhi::Format::RGB32_FLOAT).setVertexOffset(u64(p.first_vertex) * sizeof(MeshVertex)).setVertexCount(p.vertices).setVertexStride(sizeof(MeshVertex));
        nvrhi::rt::GeometryDesc g;
        g.setTriangles(t).setFlags(nvrhi::rt::GeometryFlags::Opaque);
        nvrhi::rt::AccelStructDesc a;
        a.addBottomLevelGeometry(g).setBuildFlags(nvrhi::rt::AccelStructBuildFlags::PreferFastTrace).setDebugName("rays_" + name + "_" + p.name);
        p.rays = d->createAccelStruct(a);
        cmd->buildBottomLevelAccelStruct(p.rays, &g, 1, a.buildFlags);
    }
}

constexpr size_t kMixed = ZoneSet::kMost;  // triangles that lie in several zones come last

void Meshes::sort_by_zone(Mesh& mesh, const ShipType& type, std::span<const std::byte> vertices, std::vector<u32>& indices) {
    const Part& hull = mesh.parts[0];
    const auto* v = reinterpret_cast<const MeshVertex*>(vertices.data()) + hull.first_vertex;
    const std::vector<u32> old(indices.begin() + hull.first_index, indices.begin() + hull.first_index + hull.indices);
    auto zone_of = [&](size_t t) {
        const u32 a = v[old[t * 3]].normal >> 24, b = v[old[t * 3 + 1]].normal >> 24, c = v[old[t * 3 + 2]].normal >> 24;
        return a == b && b == c && a < kMixed ? size_t(a) : kMixed;
    };
    std::vector<u8> zone(old.size() / 3);
    std::array<u32, kMixed + 1> count{}, at{};
    for (size_t t = 0; t < zone.size(); ++t) ++count[zone[t] = u8(zone_of(t))];
    mesh.zones.clear();
    for (u32 z = 0, sum = 0; z <= kMixed; ++z) { at[z] = sum; mesh.zones.emplace_back(hull.first_index + sum * 3, count[z] * 3); sum += count[z]; }
    for (size_t t = 0; t < zone.size(); ++t) std::copy_n(old.begin() + std::ptrdiff_t(t * 3), 3, indices.begin() + hull.first_index + at[zone[t]]++ * 3);

    // Plates that lie across several zones are cut up into small ones for the shadow rays, each in one zone. What is drawn is cut pixel by pixel.
    // That takes half a second for a large ship, so it is done aside, long before the first piece breaks off.
    const auto [first, amount] = mesh.zones[kMixed];
    if (!amount) return;
    std::vector<std::array<Vec3, 3>> mixed;
    for (u32 k = first; k < first + amount; k += 3) mixed.push_back({v[indices[k]].position, v[indices[k + 1]].position, v[indices[k + 2]].position});
    mesh.split = std::make_shared<Split>();
    mesh.split->made = std::async(std::launch::async, [mixed = std::move(mixed), boxes = [&] { auto b = type.zones; for (const auto& d : type.doors) b[d.zone].low = b[d.zone].high = {1e9f, 1e9f, 1e9f}; return b; }(), fine = type.length_m * 0.012f] {
        std::vector<std::pair<u32, std::array<Vec3, 3>>> pieces;
        auto nearest = [&](Vec3 p) {
            u32 best = 0;
            double least = 1e30;
            for (u32 z = 0; z < boxes.size(); ++z) if (const double d = distance_to_box(p, boxes[z].low, boxes[z].high); d < least) { least = d; best = z; }
            return best;
        };
        const std::function<void(const std::array<Vec3, 3>&)> split = [&](const std::array<Vec3, 3>& t) {
            const float ab = length(t[1] - t[0]), bc = length(t[2] - t[1]), ca = length(t[0] - t[2]), longest = std::max({ab, bc, ca});
            const u32 z = nearest((t[0] + t[1] + t[2]) * (1.f / 3));
            if (longest <= fine || pieces.size() > 400000 || (nearest(t[0]) == z && nearest(t[1]) == z && nearest(t[2]) == z)) { pieces.emplace_back(z, t); return; }
            const size_t i = longest == ab ? 0 : longest == bc ? 1 : 2;
            const Vec3 a = t[i], b = t[(i + 1) % 3], c = t[(i + 2) % 3], m = (a + b) * 0.5f;
            split({a, m, c});
            split({m, b, c});
        };
        for (const auto& t : mixed) split(t);
        std::ranges::stable_sort(pieces, {}, [](const auto& p) { return p.first; });
        return pieces;
    });
}

// Takes over what was cut up aside, the first time it is needed.
void Meshes::finish(Split& s, nvrhi::ICommandList* cmd) {
    if (!s.made.valid()) return;
    const auto pieces = s.made.get();
    s.zones.assign(kMixed, {0, 0});
    std::vector<Vec3> points;
    std::vector<u32> order;
    for (const auto& [z, t] : pieces) {
        if (!s.zones[z].second) s.zones[z].first = u32(order.size());
        s.zones[z].second += 3;
        for (const Vec3& p : t) { order.push_back(u32(order.size())); points.push_back(p); }
    }
    s.count = u32(points.size());
    if (points.empty()) return;
    nvrhi::BufferDesc b;
    b.byteSize = points.size() * sizeof(Vec3);
    b.debugName = "split_vertices";
    b.isVertexBuffer = b.isAccelStructBuildInput = true;
    b.initialState = nvrhi::ResourceStates::AccelStructBuildInput;
    b.keepInitialState = true;
    s.vertices = gpu_.device()->createBuffer(b);
    b.byteSize = order.size() * 4;
    b.debugName = "split_indices";
    b.isIndexBuffer = true;
    s.indices = gpu_.device()->createBuffer(b);
    cmd->writeBuffer(s.vertices, points.data(), points.size() * sizeof(Vec3));
    cmd->writeBuffer(s.indices, order.data(), order.size() * 4);
}

const Meshes::Cut& Meshes::cut(const Mesh& mesh, ZoneSet gone, nvrhi::ICommandList* cmd) {
    const double now = seconds_since_start();
    std::erase_if(cuts_, [&](const auto& c) { return now - c.second.used > 20; });
    Cut& c = cuts_[{mesh.vertices.Get(), gone}];
    c.used = now;
    if (!c.ranges.empty() || mesh.zones.empty()) return c;
    for (size_t z = 0; z <= kMixed; ++z) {
        const auto [first, count] = mesh.zones[z];
        if (!count || (z < kMixed && gone.has(u32(z)))) continue;
        if (!c.ranges.empty() && c.ranges.back().first + c.ranges.back().second == first) c.ranges.back().second += count; else c.ranges.emplace_back(first, count);
    }
    if (c.ranges.empty()) c.ranges.emplace_back(mesh.parts[0].first_index, 0);
    const Part& hull = mesh.parts[0];
    std::vector<nvrhi::rt::GeometryDesc> list;
    std::vector<std::pair<u32, u32>> small;
    if (mesh.split) finish(*mesh.split, cmd);
    if (mesh.split) for (size_t z = 0; z < mesh.split->zones.size(); ++z) if (const auto [first, count] = mesh.split->zones[z]; count && !gone.has(u32(z))) { if (!small.empty() && small.back().first + small.back().second == first) small.back().second += count; else small.emplace_back(first, count); }
    for (const auto& [first, count] : small) {
        nvrhi::rt::GeometryTriangles t;
        t.setIndexBuffer(mesh.split->indices).setIndexFormat(nvrhi::Format::R32_UINT).setIndexOffset(u64(first) * 4).setIndexCount(count);
        t.setVertexBuffer(mesh.split->vertices).setVertexFormat(nvrhi::Format::RGB32_FLOAT).setVertexCount(mesh.split->count).setVertexStride(sizeof(Vec3));
        nvrhi::rt::GeometryDesc g;
        g.setTriangles(t).setFlags(nvrhi::rt::GeometryFlags::Opaque);
        list.push_back(g);
    }
    for (auto [first, count] : c.ranges) {
        const auto [mixed, amount] = mesh.zones[kMixed];
        if (amount && first + count == mixed + amount) count -= amount;
        if (!count) continue;
        nvrhi::rt::GeometryTriangles t;
        t.setIndexBuffer(mesh.indices).setIndexFormat(nvrhi::Format::R32_UINT).setIndexOffset(u64(first) * 4).setIndexCount(count);
        t.setVertexBuffer(mesh.vertices).setVertexFormat(nvrhi::Format::RGB32_FLOAT).setVertexOffset(u64(hull.first_vertex) * sizeof(MeshVertex)).setVertexCount(hull.vertices).setVertexStride(sizeof(MeshVertex));
        nvrhi::rt::GeometryDesc g;
        g.setTriangles(t).setFlags(nvrhi::rt::GeometryFlags::Opaque);
        list.push_back(g);
    }
    if (list.empty()) return c;
    nvrhi::rt::AccelStructDesc a;
    a.bottomLevelGeometries.assign(list.begin(), list.end());
    a.setBuildFlags(nvrhi::rt::AccelStructBuildFlags::PreferFastBuild).setDebugName("rays_cut");
    c.rays = gpu_.device()->createAccelStruct(a);
    cmd->buildBottomLevelAccelStruct(c.rays, list.data(), list.size(), a.buildFlags);
    return c;
}

bool Meshes::load(Mesh& mesh, const fs::path& file, const ShipType& type, nvrhi::ICommandList* cmd) {
    const std::string& name = type.id;
    const auto text = read_text(file);
    if (!text) return false;
    struct Head { char magic[4]; u32 version, parts, vertices, indices; } head{};
    struct Row { char name[32]; u32 first_vertex, vertices, first_index, indices; Vec3 low, high; };
    static_assert(sizeof(Row) == 72 && sizeof(MeshVertex) == 24);
    if (text->size() >= sizeof head) std::memcpy(&head, text->data(), sizeof head);
    const u64 rows_at = sizeof head, vertices_at = rows_at + u64(head.parts) * sizeof(Row), indices_at = vertices_at + u64(head.vertices) * sizeof(MeshVertex);
    if (std::string_view(head.magic, 4) != "SSGM" || head.version != 2 || !head.parts || text->size() != indices_at + u64(head.indices) * 4) {
        log_error("{} is not a model this version can read. Build it again with tools/models.ps1", file.string());
        return false;
    }
    for (u32 i = 0; i < head.parts; ++i) {
        Row r;
        std::memcpy(&r, text->data() + rows_at + i * sizeof(Row), sizeof r);
        if (u64(r.first_vertex) + r.vertices > head.vertices || u64(r.first_index) + r.indices > head.indices) { mesh = {}; log_error("{} is damaged", file.string()); return false; }
        mesh.parts.push_back({std::string(r.name, strnlen(r.name, 32)), r.first_vertex, r.vertices, r.first_index, r.indices, r.low, r.high, nullptr});
    }
    u64 sum[3]{}, n = 0;  // the average paint, for its picture from far away
    for (u32 i = 0; i < mesh.parts[0].vertices; i += 7, ++n) {
        MeshVertex v;
        std::memcpy(&v, text->data() + vertices_at + u64(mesh.parts[0].first_vertex + i) * sizeof v, sizeof v);
        for (int k = 0; k < 3; ++k) sum[k] += v.colour >> (8 * k) & 255;
    }
    if (n) mesh.mean_colour = 0xff000000u | u32(sum[2] / n) << 16 | u32(sum[1] / n) << 8 | u32(sum[0] / n);
    const auto bytes = std::as_bytes(std::span(*text));
    std::vector<u32> indices(head.indices);
    std::memcpy(indices.data(), text->data() + indices_at, indices.size() * 4);
    sort_by_zone(mesh, type, bytes.subspan(vertices_at, indices_at - vertices_at), indices);
    upload(mesh, name, bytes.subspan(vertices_at, indices_at - vertices_at), std::as_bytes(std::span(indices)), cmd);
    return true;
}

const Meshes::Ship& Meshes::of(const ShipType& type, nvrhi::ICommandList* cmd) {
    Made& m = made_[type.id];
    const double now = seconds_since_start();
    if (m.ship.solid.vertices && m.hash == type.content_hash && now - m.checked < 1) return m.ship;
    const fs::path file = project_root() / "data" / "ships" / type.id / "model.mesh";
    std::error_code ec;
    const auto time = fs::last_write_time(file, ec);
    const bool first = m.checked < 0;
    m.checked = now;
    bool fresh_model = false;
    if (!ec && (first || time != m.time)) {
        m.time = time;
        Mesh fresh;
        if (load(fresh, file, type, cmd)) { m.ship.close = std::move(fresh); fresh_model = true; }
    }
    if (first || fresh_model || m.hash != type.content_hash) {
        m.hash = type.content_hash;
        // Which part of the model each kind of turret is.
        Mesh& close = m.ship.close;
        close.of_kind.clear();
        close.guns_of_kind.clear();
        m.ship.detailed = !close.parts.empty();
        for (const auto& k : type.turret_kinds) {
            const auto p = std::ranges::find(close.parts, k.id, &Part::name);
            if (p == close.parts.end()) { if (m.ship.detailed) log_warn("the model of {} has no turret called {}: build it again with tools/models.ps1", type.id, k.id); m.ship.detailed = false; }
            close.of_kind.push_back(u32(p - close.parts.begin()));
            const auto g = std::ranges::find(close.parts, k.id + "_guns", &Part::name);
            close.guns_of_kind.push_back(g == close.parts.end() ? 0 : u32(g - close.parts.begin()));
        }
        close.of_door.clear();
        for (const auto& d : type.doors) {
            const auto p = std::ranges::find(close.parts, "door_" + d.id, &Part::name);
            if (p == close.parts.end()) { if (m.ship.detailed) log_warn("the model of {} has no door called {}: build it again with tools/models.ps1", type.id, d.id); m.ship.detailed = false; }
            close.of_door.push_back(u32(p - close.parts.begin()));
        }
        std::vector<MeshVertex> v;
        Mesh solid;
        auto part = [&](const std::string& name, const HitShape& shape) {
            const u32 from = u32(v.size());
            add_shape(v, shape, close.mean_colour);
            Part p{name, from, u32(v.size()) - from, from, u32(v.size()) - from, {1e30f, 1e30f, 1e30f}, {-1e30f, -1e30f, -1e30f}, nullptr};
            for (u32 i = from; i < v.size(); ++i) {
                const Vec3 q = v[i].position;
                p.low = {std::min(p.low.x, q.x), std::min(p.low.y, q.y), std::min(p.low.z, q.z)};
                p.high = {std::max(p.high.x, q.x), std::max(p.high.y, q.y), std::max(p.high.z, q.z)};
            }
            solid.parts.push_back(std::move(p));
        };
        part("hull", type.shape);
        for (const auto& k : type.turret_kinds) if (!k.shape.empty()) { solid.of_kind.push_back(u32(solid.parts.size())); part(k.id, k.shape); } else solid.of_kind.push_back(0);
        for (const auto& k : type.turret_kinds) if (!k.guns.empty()) { solid.guns_of_kind.push_back(u32(solid.parts.size())); part(k.id + "_guns", k.guns); } else solid.guns_of_kind.push_back(0);
        for (const auto& d : type.doors) { solid.of_door.push_back(u32(solid.parts.size())); part("door_" + d.id, d.shape); }
        std::vector<u32> order(v.size());
        for (const Part& p : solid.parts) for (u32 i = 0; i < p.indices; ++i) order[p.first_index + i] = i;
        sort_by_zone(solid, type, std::as_bytes(std::span(v)), order);
        upload(solid, type.id + "_solid", std::as_bytes(std::span(v)), std::as_bytes(std::span(order)), cmd);
        m.ship.solid = std::move(solid);
        m.ship.triangles = 0;
        const Mesh& shown = m.ship.detailed ? close : m.ship.solid;
        for (const Part& p : shown.parts) if (&p == shown.parts.data()) m.ship.triangles += p.indices / 3;
        for (const u32 d : shown.of_door) m.ship.triangles += shown.parts[d].indices / 3;
        for (const auto& u : type.turrets) m.ship.triangles += (shown.parts[shown.of_kind[u.kind]].indices + (shown.guns_of_kind[u.kind] ? shown.parts[shown.guns_of_kind[u.kind]].indices : 0)) / 3;
        m.turrets = u32(type.turrets.size());
    }
    return m.ship;
}

Json Meshes::list() const {
    Json out = Json::object();
    for (const auto& [id, m] : made_) out[id] = {{"detailed", m.ship.detailed}, {"triangles", m.ship.triangles}, {"turrets", m.turrets}, {"across_zones", m.ship.close.zones.empty() ? 0 : m.ship.close.zones.back().second / 3}};
    return out;
}

}  // namespace ssg
