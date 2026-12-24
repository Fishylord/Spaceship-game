// The bodies of missiles and torpedoes, turned like on a lathe and then dressed with fins, jets, bands and bolts.
// They are made here and not in Blender: a missile is a round thing of a few dozen parts, and all its sizes come from data/weapons.json.
#include "engine/meshes.h"

#include <numbers>

namespace ssg {
namespace {

constexpr float kPi = std::numbers::pi_v<float>;

struct Paint { Vec3 colour; float rough = 0.5f, metal = 0.3f, glow = 0; };

struct Maker {
    std::vector<MeshVertex> v;
    void corner(Vec3 p, Vec3 n, const Paint& c) {
        const auto small = [](float x) { return u32(u8(int8_t(std::round(std::clamp(x, -1.f, 1.f) * 127)))); };
        const auto byte = [](float x) { return u32(std::round(std::clamp(x, 0.f, 1.f) * 255)); };
        v.push_back({p, small(n.x) | small(n.y) << 8 | small(n.z) << 16, byte(c.colour.x) | byte(c.colour.y) << 8 | byte(c.colour.z) << 16 | 0xff000000u, byte(c.rough) | byte(c.metal) << 8 | byte(c.glow) << 16});
    }
    void quad(Vec3 a, Vec3 b, Vec3 c, Vec3 d, Vec3 na, Vec3 nb, Vec3 nc, Vec3 nd, const Paint& p) {
        corner(a, na, p); corner(b, nb, p); corner(c, nc, p);
        corner(a, na, p); corner(c, nc, p); corner(d, nd, p);
    }
    // One ring of the body, from z0 with radius r0 to z1 with r1; forward is -z. Bent outwards or inwards as the profile goes.
    void ring(float z0, float r0, float z1, float r1, const Paint& p, int sides, Vec3 mid = {}) {
        const float dz = z1 - z0, dr = r1 - r0, n = std::max(1e-6f, std::hypot(dz, dr));
        const float out = std::abs(dz) / n, along = (dz >= 0 ? -dr : dr) / n;
        for (int i = 0; i < sides; ++i) {
            const float a = 2 * kPi * float(i) / float(sides), b = 2 * kPi * float(i + 1) / float(sides);
            const Vec3 ea{std::cos(a), std::sin(a), 0}, eb{std::cos(b), std::sin(b), 0};
            const Vec3 na = normalized(ea * out + Vec3{0, 0, along}), nb = normalized(eb * out + Vec3{0, 0, along});
            quad(mid + ea * r0 + Vec3{0, 0, z0}, mid + eb * r0 + Vec3{0, 0, z0}, mid + eb * r1 + Vec3{0, 0, z1}, mid + ea * r1 + Vec3{0, 0, z1}, na, nb, nb, na, p);
        }
    }
    void box(Vec3 c, Vec3 x, Vec3 y, Vec3 z, const Paint& p) {  // half axes
        for (const auto& [n, a, b] : {std::tuple{x, y, z}, {y, z, x}, {z, x, y}})
            for (const float s : {1.f, -1.f}) { const Vec3 m = c + n * s, k = normalized(n) * s; quad(m - a - b, m + a - b, m + a + b, m - a + b, k, k, k, k, p); }
    }
    // A thin plate that stands out from the body: root from z0 to z1 at radius r, tip from t0 to t1 at radius q.
    void fin(float turn, float r, float z0, float z1, float q, float t0, float t1, float thick, const Paint& p) {
        const Vec3 out{std::cos(turn), std::sin(turn), 0}, side{-std::sin(turn), std::cos(turn), 0};
        const Vec3 a = out * r + Vec3{0, 0, z0}, b = out * r + Vec3{0, 0, z1}, c = out * q + Vec3{0, 0, t1}, d = out * q + Vec3{0, 0, t0};
        const float tip = thick * 0.45f;
        for (const float s : {1.f, -1.f}) quad(a + side * (thick * s), b + side * (thick * s), c + side * (tip * s), d + side * (tip * s), side * s, side * s, side * s, side * s, p);
        const auto edge = [&](Vec3 u, Vec3 w, float tu, float tw) { const Vec3 n = normalized(cross(side, w - u)); quad(u - side * tu, u + side * tu, w + side * tw, w - side * tw, n, n, n, n, p); };
        edge(a, d, thick, tip); edge(d, c, tip, tip); edge(c, b, tip, thick);
    }
    void nozzle(float z, float r, float length, const Paint& metal, Vec3 hot, int sides, Vec3 mid = {}) {
        ring(z, r * 0.62f, z + length * 0.35f, r * 0.7f, metal, sides, mid);
        ring(z + length * 0.35f, r * 0.7f, z + length, r, metal, sides, mid);
        ring(z + length, r, z + length * 0.98f, r * 0.9f, metal, sides, mid);
        ring(z + length * 0.98f, r * 0.9f, z + length * 0.3f, r * 0.45f, {metal.colour * 0.35f, 0.8f, 0.4f, 0.05f}, sides, mid);
        ring(z + length * 0.3f, r * 0.45f, z + length * 0.3f, 0.001f, {hot, 0.5f, 0, 0.9f}, sides, mid);
    }
};

struct Step { float z, r; Paint paint; };  // the paint of the ring that ends here

}  // namespace

// Length 1, nose at z -0.5. The renderer scales it.
std::vector<MeshVertex> missile_shape(const std::string& id, Vec3 hot) {
    Maker m;
    const Paint grey{{0.52f, 0.54f, 0.57f}, 0.42f, 0.55f}, dark{{0.13f, 0.14f, 0.16f}, 0.6f, 0.4f}, white{{0.78f, 0.78f, 0.75f}, 0.5f, 0.15f}, steel{{0.34f, 0.35f, 0.38f}, 0.32f, 0.85f}, brass{{0.62f, 0.45f, 0.19f}, 0.3f, 0.9f},
                red{{0.52f, 0.09f, 0.06f}, 0.55f, 0.15f}, amber{{0.72f, 0.47f, 0.07f}, 0.55f, 0.1f}, lamp{hot, 0.4f, 0, 0.8f};
    auto lathe = [&](std::initializer_list<Step> steps, int sides) { const Step* last = nullptr; for (const Step& s : steps) { if (last) m.ring(last->z, last->r, s.z, s.r, s.paint, sides); last = &s; } };
    auto bolts = [&](float z, float r, int n, float size, const Paint& p) { for (int i = 0; i < n; ++i) { const float a = 2 * kPi * (float(i) + 0.5f) / float(n); const Vec3 out{std::cos(a), std::sin(a), 0}, side{-out.y, out.x, 0}; m.box(out * (r + size * 0.4f) + Vec3{0, 0, z}, side * size, out * (size * 0.5f), Vec3{0, 0, size}, p); } };
    auto ribs = [&](float z0, float z1, float r, int n, float wide, float high, const Paint& p) { for (int i = 0; i < n; ++i) { const float a = 2 * kPi * float(i) / float(n); const Vec3 out{std::cos(a), std::sin(a), 0}, side{-out.y, out.x, 0}; m.box(out * r + Vec3{0, 0, (z0 + z1) / 2}, side * wide, out * high, Vec3{0, 0, (z1 - z0) / 2}, p); } };
    auto jets = [&](float z, float r, int n, float size) {  // side thrusters: a block with a dark mouth
        for (int i = 0; i < n; ++i) {
            const float a = 2 * kPi * (float(i) + 0.5f) / float(n);
            const Vec3 out{std::cos(a), std::sin(a), 0}, side{-out.y, out.x, 0};
            m.box(out * (r + size * 0.3f) + Vec3{0, 0, z}, side * (size * 0.8f), out * (size * 0.5f), Vec3{0, 0, size * 1.6f}, steel);
            for (const float s : {-0.8f, 0.8f}) m.box(out * (r + size * 0.82f) + Vec3{0, 0, z + s * size}, side * (size * 0.4f), out * (size * 0.06f), Vec3{0, 0, size * 0.45f}, dark);
        }
    };
    if (id == "proton_torpedo") {  // stubby, with the charge glowing behind a cage
        lathe({{-0.5f, 0.001f, steel}, {-0.495f, 0.03f, steel}, {-0.47f, 0.062f, steel}, {-0.43f, 0.085f, steel}, {-0.42f, 0.085f, dark}, {-0.415f, 0.076f, dark}, {-0.30f, 0.076f, lamp}, {-0.295f, 0.098f, dark}, {-0.28f, 0.102f, steel}, {-0.10f, 0.102f, white},
               {-0.095f, 0.097f, dark}, {-0.085f, 0.097f, dark}, {-0.08f, 0.102f, dark}, {0.0f, 0.102f, red}, {0.005f, 0.098f, dark}, {0.015f, 0.098f, dark}, {0.02f, 0.102f, dark}, {0.24f, 0.102f, grey}, {0.25f, 0.108f, steel}, {0.30f, 0.108f, steel}, {0.31f, 0.098f, steel}, {0.40f, 0.080f, dark}, {0.41f, 0.02f, dark}}, 32);
        ribs(-0.42f, -0.29f, 0.084f, 8, 0.006f, 0.010f, steel);
        bolts(-0.27f, 0.102f, 16, 0.004f, dark); bolts(0.225f, 0.102f, 16, 0.004f, dark); bolts(-0.115f, 0.102f, 16, 0.004f, steel);
        ribs(0.03f, 0.23f, 0.102f, 4, 0.008f, 0.006f, steel);
        for (int i = 0; i < 4; ++i) m.fin((float(i) + 0.5f) * kPi / 2, 0.098f, 0.22f, 0.40f, 0.185f, 0.33f, 0.43f, 0.006f, grey);
        m.nozzle(0.40f, 0.072f, 0.10f, steel, hot, 28);
        return std::move(m.v);
    }
    if (id == "concussion_missile") {  // slim and pointed, with jets behind the nose and long strakes
        lathe({{-0.5f, 0.001f, dark}, {-0.47f, 0.014f, dark}, {-0.42f, 0.031f, dark}, {-0.36f, 0.045f, dark}, {-0.35f, 0.047f, brass}, {-0.33f, 0.050f, brass}, {-0.325f, 0.047f, dark}, {-0.24f, 0.050f, steel}, {-0.235f, 0.054f, dark}, {-0.12f, 0.054f, white}, {-0.115f, 0.050f, dark}, {-0.105f, 0.050f, lamp}, {-0.10f, 0.054f, dark},
               {-0.06f, 0.054f, amber}, {0.18f, 0.054f, white}, {0.185f, 0.050f, dark}, {0.195f, 0.050f, dark}, {0.20f, 0.054f, dark}, {0.38f, 0.054f, grey}, {0.39f, 0.058f, steel}, {0.42f, 0.058f, steel}, {0.43f, 0.045f, dark}, {0.44f, 0.01f, dark}}, 32);
        jets(-0.285f, 0.048f, 4, 0.013f);
        bolts(-0.225f, 0.054f, 12, 0.0026f, dark); bolts(0.17f, 0.054f, 12, 0.0026f, dark); bolts(0.215f, 0.054f, 12, 0.0026f, dark);
        for (int i = 0; i < 4; ++i) { const float a = (float(i) + 0.5f) * kPi / 2; m.fin(a, 0.052f, -0.05f, 0.24f, 0.078f, 0.03f, 0.22f, 0.003f, steel); m.fin(a, 0.052f, 0.30f, 0.42f, 0.135f, 0.38f, 0.45f, 0.0035f, grey); }
        m.nozzle(0.43f, 0.042f, 0.07f, steel, hot, 28);
        return std::move(m.v);
    }
    if (id == "fury_missile") {  // Imperial: heavy, riveted, warning bands, a brass fuse
        lathe({{-0.5f, 0.001f, brass}, {-0.495f, 0.012f, brass}, {-0.46f, 0.016f, brass}, {-0.455f, 0.030f, brass}, {-0.43f, 0.040f, steel}, {-0.36f, 0.064f, red}, {-0.31f, 0.074f, red}, {-0.305f, 0.082f, steel}, {-0.285f, 0.082f, steel}, {-0.28f, 0.074f, dark}, {-0.16f, 0.074f, grey}, {-0.155f, 0.080f, steel}, {-0.14f, 0.080f, steel}, {-0.135f, 0.074f, dark},
               {-0.10f, 0.074f, amber}, {-0.07f, 0.074f, dark}, {-0.04f, 0.074f, amber}, {0.16f, 0.074f, grey}, {0.165f, 0.080f, steel}, {0.18f, 0.080f, steel}, {0.185f, 0.074f, dark}, {0.36f, 0.074f, grey}, {0.365f, 0.086f, steel}, {0.42f, 0.086f, steel}, {0.43f, 0.060f, dark}, {0.44f, 0.01f, dark}}, 28);
        for (const float z : {-0.295f, -0.148f, 0.172f, 0.39f}) bolts(z, z > 0.3f ? 0.086f : 0.080f, 14, 0.005f, brass);
        ribs(-0.13f, 0.155f, 0.074f, 4, 0.010f, 0.007f, steel); ribs(0.19f, 0.36f, 0.074f, 8, 0.004f, 0.005f, dark);
        for (int i = 0; i < 4; ++i) { const float a = (float(i) + 0.5f) * kPi / 2; m.fin(a, 0.07f, 0.20f, 0.42f, 0.175f, 0.33f, 0.46f, 0.007f, red); m.fin(a, 0.07f, -0.28f, -0.17f, 0.115f, -0.22f, -0.17f, 0.005f, steel); }
        m.nozzle(0.42f, 0.062f, 0.08f, steel, hot, 28);
        return std::move(m.v);
    }
    if (id == "assault_missile") {  // of the Victory: a blunt round cap as one sees it in its tube, a long body in two shades, jets at both ends, short wide fins
        lathe({{-0.5f, 0.001f, steel}, {-0.498f, 0.020f, steel}, {-0.485f, 0.024f, dark}, {-0.480f, 0.060f, white}, {-0.455f, 0.088f, white}, {-0.42f, 0.104f, white}, {-0.415f, 0.112f, steel}, {-0.39f, 0.112f, steel}, {-0.385f, 0.100f, dark}, {-0.27f, 0.100f, grey}, {-0.265f, 0.094f, dark}, {-0.25f, 0.094f, lamp}, {-0.245f, 0.100f, dark},
               {-0.12f, 0.100f, white}, {-0.115f, 0.106f, steel}, {-0.095f, 0.106f, steel}, {-0.09f, 0.100f, dark}, {-0.06f, 0.100f, red}, {0.17f, 0.100f, grey}, {0.175f, 0.106f, steel}, {0.195f, 0.106f, steel}, {0.20f, 0.100f, dark}, {0.36f, 0.100f, white}, {0.365f, 0.110f, steel}, {0.41f, 0.110f, steel}, {0.42f, 0.078f, dark}, {0.43f, 0.01f, dark}}, 32);
        jets(-0.33f, 0.100f, 4, 0.018f); jets(0.29f, 0.100f, 4, 0.018f);
        bolts(-0.402f, 0.112f, 16, 0.004f, dark); bolts(-0.105f, 0.106f, 16, 0.004f, dark); bolts(0.185f, 0.106f, 16, 0.004f, dark);
        ribs(-0.05f, 0.165f, 0.100f, 8, 0.004f, 0.005f, dark);
        for (int i = 0; i < 4; ++i) m.fin((float(i) + 0.5f) * kPi / 2, 0.095f, 0.22f, 0.41f, 0.185f, 0.32f, 0.43f, 0.006f, grey);
        m.nozzle(0.41f, 0.078f, 0.08f, steel, hot, 28);
        return std::move(m.v);
    }
    if (id == "plasma_torpedo") {  // as long as a street of houses: an armoured prow, ribs, plates, and four engine houses on fins
        const Paint iron{{0.27f, 0.28f, 0.30f}, 0.55f, 0.6f}, bone{{0.55f, 0.51f, 0.42f}, 0.6f, 0.2f};
        lathe({{-0.5f, 0.001f, brass}, {-0.49f, 0.010f, brass}, {-0.478f, 0.014f, brass}, {-0.472f, 0.026f, iron}, {-0.42f, 0.052f, iron}, {-0.415f, 0.060f, brass}, {-0.405f, 0.060f, brass}, {-0.40f, 0.054f, dark}, {-0.33f, 0.070f, red}, {-0.325f, 0.079f, brass}, {-0.31f, 0.079f, brass}, {-0.305f, 0.072f, dark}, {-0.292f, 0.072f, lamp}, {-0.288f, 0.080f, iron},
               {-0.16f, 0.080f, iron}, {-0.155f, 0.086f, steel}, {-0.145f, 0.086f, steel}, {-0.14f, 0.080f, dark}, {0.02f, 0.080f, iron}, {0.025f, 0.086f, steel}, {0.035f, 0.086f, steel}, {0.04f, 0.080f, dark}, {0.20f, 0.080f, iron}, {0.205f, 0.088f, brass}, {0.22f, 0.088f, brass}, {0.225f, 0.076f, dark}, {0.36f, 0.070f, iron}, {0.365f, 0.080f, steel}, {0.40f, 0.080f, steel}, {0.41f, 0.05f, dark}, {0.42f, 0.01f, dark}}, 48);
        ribs(-0.285f, -0.165f, 0.080f, 16, 0.0028f, 0.0040f, steel); ribs(-0.135f, 0.018f, 0.080f, 16, 0.0028f, 0.0040f, steel); ribs(0.045f, 0.198f, 0.080f, 16, 0.0028f, 0.0040f, steel); ribs(0.23f, 0.355f, 0.073f, 12, 0.004f, 0.005f, steel);
        for (const float z : {-0.41f, -0.318f, -0.15f, 0.03f, 0.212f, 0.38f}) bolts(z, z < -0.4f ? 0.060f : z > 0.3f ? 0.080f : 0.087f, 40, 0.0014f, brass);
        for (int ring = 0; ring < 9; ++ring) { const float z = -0.27f + 0.05f * float(ring); if (std::abs(z + 0.15f) > 0.02f && std::abs(z - 0.03f) > 0.02f) bolts(z, 0.080f, 48, 0.0009f, steel); }
        for (int i = 0; i < 4; ++i) {  // small plates with lamps beside them, and a spine of pipes
            const float a = float(i) * kPi / 2;
            const Vec3 out{std::cos(a), std::sin(a), 0}, side{-out.y, out.x, 0};
            m.box(out * 0.083f + Vec3{0, 0, -0.06f}, side * 0.012f, out * 0.0025f, {0, 0, 0.045f}, bone);
            for (int k = 0; k < 6; ++k) m.box(out * 0.0858f + side * 0.009f * (k % 2 ? 1.f : -1.f) + Vec3{0, 0, -0.095f + 0.014f * float(k)}, side * 0.0012f, out * 0.0006f, {0, 0, 0.0012f}, lamp);
            for (const float s : {-0.006f, 0.f, 0.006f}) m.box(out * 0.084f + side * s + Vec3{0, 0, 0.12f}, side * 0.0018f, out * 0.0022f, {0, 0, 0.072f}, s == 0 ? brass : dark);
            const float b = a + kPi / 4;
            m.fin(b, 0.070f, 0.20f, 0.40f, 0.150f, 0.29f, 0.43f, 0.006f, red);
            m.fin(b, 0.076f, -0.26f, -0.18f, 0.105f, -0.22f, -0.185f, 0.004f, steel);
            const Vec3 pod{std::cos(b) * 0.152f, std::sin(b) * 0.152f, 0};
            m.ring(0.27f, 0.004f, 0.29f, 0.018f, brass, 20, pod); m.ring(0.29f, 0.018f, 0.31f, 0.024f, iron, 20, pod); m.ring(0.31f, 0.024f, 0.41f, 0.024f, iron, 20, pod); m.ring(0.41f, 0.024f, 0.415f, 0.028f, brass, 20, pod); m.ring(0.415f, 0.028f, 0.43f, 0.028f, brass, 20, pod); m.ring(0.43f, 0.028f, 0.43f, 0.005f, dark, 20, pod);
            m.nozzle(0.43f, 0.022f, 0.035f, steel, hot, 20, pod);
        }
        m.nozzle(0.40f, 0.062f, 0.085f, steel, hot, 40);
        return std::move(m.v);
    }
    // The heavy proton torpedo of the Mon Calamari, and whatever has no body of its own: smooth, in three swellings, with jets fore and aft.
    const Paint shell{{0.50f, 0.53f, 0.58f}, 0.45f, 0.35f}, pale{{0.66f, 0.68f, 0.70f}, 0.5f, 0.2f};
    lathe({{-0.5f, 0.001f, steel}, {-0.495f, 0.016f, steel}, {-0.48f, 0.034f, steel}, {-0.455f, 0.052f, steel}, {-0.42f, 0.068f, pale}, {-0.38f, 0.078f, pale}, {-0.33f, 0.083f, pale}, {-0.325f, 0.076f, dark}, {-0.31f, 0.076f, lamp}, {-0.305f, 0.084f, dark}, {-0.22f, 0.088f, shell}, {-0.13f, 0.085f, shell}, {-0.08f, 0.078f, shell}, {-0.075f, 0.072f, dark}, {-0.06f, 0.072f, dark},
           {-0.055f, 0.079f, dark}, {0.0f, 0.086f, pale}, {0.07f, 0.088f, pale}, {0.14f, 0.084f, pale}, {0.18f, 0.077f, pale}, {0.185f, 0.071f, dark}, {0.20f, 0.071f, dark}, {0.205f, 0.077f, dark}, {0.26f, 0.081f, shell}, {0.33f, 0.079f, shell}, {0.39f, 0.069f, shell}, {0.395f, 0.074f, steel}, {0.42f, 0.074f, steel}, {0.43f, 0.055f, dark}, {0.44f, 0.01f, dark}}, 48);
    jets(-0.20f, 0.086f, 4, 0.014f); jets(0.29f, 0.080f, 4, 0.014f);
    bolts(-0.345f, 0.082f, 28, 0.0018f, dark); bolts(-0.115f, 0.084f, 28, 0.0018f, dark); bolts(0.155f, 0.082f, 28, 0.0018f, dark); bolts(0.225f, 0.079f, 28, 0.0018f, dark); bolts(0.408f, 0.074f, 28, 0.002f, dark);
    for (int i = 0; i < 4; ++i) { const float a = float(i) * kPi / 2; const Vec3 out{std::cos(a), std::sin(a), 0}, side{-out.y, out.x, 0}; for (const auto& [z, l] : {std::pair{0.04f, 0.03f}, {-0.25f, 0.02f}}) { m.box(out * 0.0875f + Vec3{0, 0, z}, side * 0.012f, out * 0.002f, {0, 0, l}, steel); m.box(out * 0.0885f + Vec3{0, 0, z}, side * 0.008f, out * 0.002f, {0, 0, l * 0.7f}, dark); } m.fin(a, 0.070f, 0.30f, 0.41f, 0.115f, 0.36f, 0.43f, 0.005f, shell); }
    for (int i = 0; i < 6; ++i) { const float a = (float(i) + 0.5f) * kPi / 3; m.nozzle(0.41f, 0.017f, 0.045f, steel, hot, 18, {std::cos(a) * 0.053f, std::sin(a) * 0.053f, 0}); }
    m.nozzle(0.42f, 0.040f, 0.08f, steel, hot, 32);
    return std::move(m.v);
}

const Meshes::Mesh& Meshes::missile(const WeaponType& type, nvrhi::ICommandList* cmd) {
    Mesh& mesh = missiles_[type.id];
    if (mesh.vertices) return mesh;
    const std::vector<MeshVertex> v = missile_shape(type.id, {float(type.colour >> 16 & 255) / 255, float(type.colour >> 8 & 255) / 255, float(type.colour & 255) / 255});
    std::vector<u32> order(v.size());
    for (u32 i = 0; i < order.size(); ++i) order[i] = i;
    mesh.parts.push_back({"body", 0, u32(v.size()), 0, u32(v.size()), {-0.2f, -0.2f, -0.5f}, {0.2f, 0.2f, 0.5f}, nullptr});
    upload(mesh, type.id, std::as_bytes(std::span(v)), std::as_bytes(std::span(order)), cmd);
    return mesh;
}

}  // namespace ssg
