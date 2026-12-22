#include "engine/meshes.h"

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
        for (const Vec3& p : {a, b, d, a, d, e}) out.push_back({p, n, colour});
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

const Meshes::Mesh& Meshes::of(const ShipType& type, nvrhi::ICommandList* cmd) {
    auto& [hash, mesh] = made_[type.id];
    if (mesh.vertices && hash == type.content_hash) return mesh;
    hash = type.content_hash;
    const auto v = ship_boxes(type);
    nvrhi::BufferDesc d;
    d.byteSize = v.size() * sizeof(MeshVertex);
    d.debugName = "ship_" + type.id;
    d.isVertexBuffer = true;
    d.initialState = nvrhi::ResourceStates::VertexBuffer;
    d.keepInitialState = true;
    mesh.vertices = gpu_.device()->createBuffer(d);
    mesh.count = u32(v.size());
    cmd->writeBuffer(mesh.vertices, v.data(), d.byteSize);
    return mesh;
}

}  // namespace ssg
