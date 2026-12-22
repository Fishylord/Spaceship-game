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

bool Meshes::load(Mesh& mesh, const fs::path& file, const std::string& name, nvrhi::ICommandList* cmd) {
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
    upload(mesh, name, bytes.subspan(vertices_at, indices_at - vertices_at), bytes.subspan(indices_at), cmd);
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
        if (load(fresh, file, type.id, cmd)) { m.ship.close = std::move(fresh); fresh_model = true; }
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
        std::vector<u32> order(v.size());
        for (const Part& p : solid.parts) for (u32 i = 0; i < p.indices; ++i) order[p.first_index + i] = i;
        upload(solid, type.id + "_solid", std::as_bytes(std::span(v)), std::as_bytes(std::span(order)), cmd);
        m.ship.solid = std::move(solid);
        m.ship.triangles = 0;
        const Mesh& shown = m.ship.detailed ? close : m.ship.solid;
        for (const Part& p : shown.parts) if (&p == shown.parts.data()) m.ship.triangles += p.indices / 3;
        for (const auto& u : type.turrets) m.ship.triangles += (shown.parts[shown.of_kind[u.kind]].indices + (shown.guns_of_kind[u.kind] ? shown.parts[shown.guns_of_kind[u.kind]].indices : 0)) / 3;
        m.turrets = u32(type.turrets.size());
    }
    return m.ship;
}

Json Meshes::list() const {
    Json out = Json::object();
    for (const auto& [id, m] : made_) out[id] = {{"detailed", m.ship.detailed}, {"triangles", m.ship.triangles}, {"turrets", m.turrets}};
    return out;
}

}  // namespace ssg
