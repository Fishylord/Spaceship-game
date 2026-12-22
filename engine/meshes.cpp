#include "engine/meshes.h"
#include "base/files.h"

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>

namespace ssg {
namespace {

u32 colour_of(const std::string& hex) {
    u32 v = 0x9a9d9f;
    if (hex.size() == 7 && hex[0] == '#') v = u32(std::strtoul(hex.c_str() + 1, nullptr, 16));
    return 0xff000000u | (v & 0xff) << 16 | (v & 0xff00) | (v >> 16 & 0xff);
}

// Corners: x left/right, y down/up, z front/back.
void add_box(std::vector<MeshVertex>& out, const std::array<Vec3, 8>& c, u32 colour) {
    static constexpr int faces[6][4] = {{0, 1, 3, 2}, {4, 6, 7, 5}, {0, 4, 5, 1}, {2, 3, 7, 6}, {0, 2, 6, 4}, {1, 5, 7, 3}};
    const Vec3 middle = [&] { Vec3 m; for (const auto& p : c) m = m + p * 0.125f; return m; }();
    for (const auto& f : faces) {
        const Vec3 a = c[size_t(f[0])], b = c[size_t(f[1])], d = c[size_t(f[2])], e = c[size_t(f[3])];
        Vec3 n = cross(d - a, e - b);
        if (length(n) < 1e-9f) continue;
        n = normalized(n);
        if (dot(n, (a + b + d + e) * 0.25f - middle) < 0) n = n * -1.f;
        const auto small = [](float v) { return u32(u8(int8_t(std::round(v * 127)))); };
        const u32 packed = small(n.x) | small(n.y) << 8 | small(n.z) << 16;
        for (const Vec3& p : {a, b, d, a, d, e}) out.push_back({p, packed, colour, 0x00000099u | 26u << 8});
    }
}

}  // namespace

std::vector<MeshVertex> ship_boxes(const ShipType& type) {
    std::vector<MeshVertex> out;
    const Json blocks = type.visual.is_object() ? type.visual.value("blocks", Json()) : Json();
    auto vec = [](const Json& j, const char* key) { const Json v = j.value(key, Json::object()); return Vec3{v.value("right_m", 0.f), v.value("up_m", 0.f), v.value("fwd_m", 0.f)}; };
    if (blocks.is_array())
        for (const auto& b : blocks) {
            const Vec3 at = vec(b, "at"), size = vec(b, "size");
            const Json front = b.value("front", Json::object());  // how much narrower the front face is
            const float fx = front.value("right", 1.f), fy = front.value("up", 1.f), shift = b.value("shift_up", 0.f);
            const Quat turn = from_yaw_pitch_roll(b.value("yaw_deg", 0.f), b.value("pitch_deg", 0.f), b.value("roll_deg", 0.f));
            const Json mirror = b.value("mirror", Json::array());
            const bool right = std::ranges::find(mirror, Json("right")) != mirror.end(), up = std::ranges::find(mirror, Json("up")) != mirror.end();
            for (const float mx : right ? std::vector{1.f, -1.f} : std::vector{1.f})
                for (const float my : up ? std::vector{1.f, -1.f} : std::vector{1.f}) {
                    std::array<Vec3, 8> c;
                    for (int i = 0; i < 8; ++i) {
                        const bool back = i & 4;
                        const Vec3 p = Vec3{at.x, at.y, -at.z} + rotate(turn, {(i & 1 ? 0.5f : -0.5f) * size.x * (back ? 1 : fx), (i & 2 ? 0.5f : -0.5f) * size.y * (back ? 1 : fy) + (back ? 0 : shift), (back ? 0.5f : -0.5f) * size.z});
                        c[size_t(i)] = {p.x * mx, p.y * my, p.z};
                    }
                    add_box(out, c, colour_of(b.value("colour", "")));
                }
        }
    if (!out.empty()) return out;
    int n = 0;
    for (const auto& z : type.zones) {
        std::array<Vec3, 8> c;
        for (int i = 0; i < 8; ++i) c[size_t(i)] = {i & 1 ? z.high.x : z.low.x, i & 2 ? z.high.y : z.low.y, i & 4 ? z.high.z : z.low.z};
        const u32 shade = u32(140 + 18 * (n++ % 3));
        add_box(out, c, 0xff000000u | shade << 16 | (shade - 4) << 8 | (shade - 8));
    }
    return out;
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
    struct Head { char magic[4]; u32 version, parts, vertices, indices, placed; } head{};
    struct Row { char name[32]; u32 first_vertex, vertices, first_index, indices; Vec3 low, high; };
    struct Spot { u32 part; Vec3 at, up; float heading, sway; };
    static_assert(sizeof(Row) == 72 && sizeof(Spot) == 36 && sizeof(MeshVertex) == 24);
    if (text->size() >= sizeof head) std::memcpy(&head, text->data(), sizeof head);
    const u64 rows_at = sizeof head, spots_at = rows_at + u64(head.parts) * sizeof(Row), vertices_at = spots_at + u64(head.placed) * sizeof(Spot), indices_at = vertices_at + u64(head.vertices) * sizeof(MeshVertex);
    if (std::string_view(head.magic, 4) != "SSGM" || head.version != 1 || !head.parts || text->size() != indices_at + u64(head.indices) * 4) {
        log_error("{} is not a model this version can read. Build it again with tools/models.ps1", file.string());
        return false;
    }
    for (u32 i = 0; i < head.parts; ++i) {
        Row r;
        std::memcpy(&r, text->data() + rows_at + i * sizeof(Row), sizeof r);
        if (u64(r.first_vertex) + r.vertices > head.vertices || u64(r.first_index) + r.indices > head.indices) { mesh = {}; log_error("{} is damaged", file.string()); return false; }
        mesh.parts.push_back({std::string(r.name, strnlen(r.name, 32)), r.first_vertex, r.vertices, r.first_index, r.indices, r.low, r.high, nullptr});
    }
    for (u32 i = 0; i < head.placed; ++i) {
        Spot s;
        std::memcpy(&s, text->data() + spots_at + i * sizeof(Spot), sizeof s);
        if (s.part < head.parts) mesh.placed.push_back({s.part, s.at, normalized(s.up), s.heading, s.sway});
    }
    std::ranges::stable_sort(mesh.placed, {}, &Placed::part);
    const auto bytes = std::as_bytes(std::span(*text));
    upload(mesh, name, bytes.subspan(vertices_at, indices_at - vertices_at), bytes.subspan(indices_at), cmd);
    return true;
}

static fs::path assets_dir() {  // <build>/<preset>/bin/game.exe -> <build>/assets
    static const fs::path dir = [] {
        wchar_t name[1024]{};
        GetModuleFileNameW(nullptr, name, 1023);
        return fs::path(name).parent_path().parent_path().parent_path() / "assets";
    }();
    return dir;
}

const Meshes::Ship& Meshes::of(const ShipType& type, nvrhi::ICommandList* cmd) {
    Made& m = made_[type.id];
    const double now = seconds_since_start();
    if (m.ship.distant.vertices && m.hash == type.content_hash && now - m.checked < 1) return m.ship;
    const fs::path file = assets_dir() / (type.id + ".mesh");
    std::error_code ec;
    const auto time = fs::last_write_time(file, ec);
    const bool there = !ec, first = m.checked < 0;
    m.checked = now;
    if (first || m.hash != type.content_hash) {
        m.hash = type.content_hash;
        const auto v = ship_boxes(type);
        std::vector<u32> order(v.size());
        for (u32 i = 0; i < order.size(); ++i) order[i] = i;
        Mesh far_mesh;
        far_mesh.parts.push_back({"boxes", 0, u32(v.size()), 0, u32(v.size()), {}, {}, nullptr});
        upload(far_mesh, type.id + "_boxes", std::as_bytes(std::span(v)), std::as_bytes(std::span(order)), cmd);
        m.ship.distant = std::move(far_mesh);
    }
    if (there && (first || time != m.time)) {
        m.time = time;
        Mesh fresh;
        if (load(fresh, file, type.id, cmd)) { m.ship.close = std::move(fresh); m.ship.detailed = true; }
    }
    return m.ship;
}

Json Meshes::list() const {
    Json out = Json::object();
    for (const auto& [id, m] : made_) {
        u64 triangles = 0;
        for (const Part& p : (m.ship.detailed ? m.ship.close : m.ship.distant).parts) triangles += p.indices / 3;
        out[id] = {{"detailed", m.ship.detailed}, {"triangles", triangles}, {"turrets", m.ship.close.placed.size()}};
    }
    return out;
}

}  // namespace ssg
