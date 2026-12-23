#include "sim/shape.h"

namespace ssg {
namespace {
Vec3 least(Vec3 a, Vec3 b) { return {std::min(a.x, b.x), std::min(a.y, b.y), std::min(a.z, b.z)}; }
Vec3 most(Vec3 a, Vec3 b) { return {std::max(a.x, b.x), std::max(a.y, b.y), std::max(a.z, b.z)}; }
}  // namespace

// Twice as far from a box counts four times; 0 inside.
static double far_from(const std::pair<Vec3, Vec3>& box, Vec3 p) {
    const Vec3 d = most(most(box.first - p, p - box.second), {0, 0, 0});
    return dot(to_double(d), to_double(d));
}

u32 HitShape::zone_at(const Triangle& t, Vec3 p) const {
    if (!t.across) return t.zone;
    u32 best = t.zone;
    double least = far_from(zones_[t.zone], p);
    for (u32 z = 0; z < zones_.size() && least > 0; ++z) if (const double d = far_from(zones_[z], p); d < least) { least = d; best = z; }
    return best;
}

void HitShape::build(std::vector<std::pair<Vec3, Vec3>> zones) {
    zones_ = std::move(zones);
    for (Triangle& t : triangles_) t.across = t.zone < zones_.size() && (far_from(zones_[t.zone], t.a) > 0 || far_from(zones_[t.zone], t.b) > 0 || far_from(zones_[t.zone], t.c) > 0);
    nodes_.clear();
    if (triangles_.empty()) return;
    nodes_.reserve(triangles_.size());
    nodes_.emplace_back();
    split(0, 0, u32(triangles_.size()));
}

void HitShape::split(u32 at, u32 begin, u32 end) {
    Vec3 low{1e30f, 1e30f, 1e30f}, high = low * -1.f;
    for (u32 i = begin; i < end; ++i) for (const Vec3& p : {triangles_[i].a, triangles_[i].b, triangles_[i].c}) { low = least(low, p); high = most(high, p); }
    nodes_[at] = {low, high, begin, end - begin};
    if (end - begin <= 4) return;
    const Vec3 size = high - low;
    const float Vec3::*axis = size.x >= size.y && size.x >= size.z ? &Vec3::x : size.y >= size.z ? &Vec3::y : &Vec3::z;
    const u32 middle = (begin + end) / 2;
    auto place = [axis](const Triangle& t) { return t.a.*axis + t.b.*axis + t.c.*axis; };
    std::nth_element(triangles_.begin() + begin, triangles_.begin() + middle, triangles_.begin() + end, [&](const Triangle& p, const Triangle& q) { return place(p) < place(q); });
    const u32 children = u32(nodes_.size());
    nodes_.resize(nodes_.size() + 2);
    nodes_[at].first = children;
    nodes_[at].count = 0;
    split(children, begin, middle);
    split(children + 1, middle, end);
}

std::optional<ShapeHit> HitShape::first(DVec3 from, DVec3 to, ZoneSet gone) const {
    std::optional<ShapeHit> best;
    if (nodes_.empty()) return best;
    const DVec3 d = to - from;
    const double ps[3] = {from.x, from.y, from.z}, ds[3] = {d.x, d.y, d.z};
    auto enters = [&](const Node& n) {  // when the path enters the box, or more than 1 if it does not
        double t0 = 0, t1 = best ? best->when : 1;
        const float a[3] = {n.low.x, n.low.y, n.low.z}, b[3] = {n.high.x, n.high.y, n.high.z};
        for (int i = 0; i < 3; ++i) {
            const double slack = 1e-4 + 1e-6 * (std::abs(double(a[i])) + std::abs(double(b[i])));
            if (std::abs(ds[i]) < 1e-12) { if (ps[i] < a[i] - slack || ps[i] > b[i] + slack) return 2.0; continue; }
            double u = (a[i] - slack - ps[i]) / ds[i], v = (b[i] + slack - ps[i]) / ds[i];
            if (u > v) std::swap(u, v);
            t0 = std::max(t0, u);
            t1 = std::min(t1, v);
            if (t0 > t1) return 2.0;
        }
        return t0;
    };
    u32 stack[64];
    int depth = 0;
    if (enters(nodes_[0]) <= 1) stack[depth++] = 0;
    while (depth) {
        const Node& n = nodes_[stack[--depth]];
        if (enters(n) > 1) continue;
        if (!n.count) {
            const double u = enters(nodes_[n.first]), v = enters(nodes_[n.first + 1]);
            const u32 near = u <= v ? n.first : n.first + 1, far = u <= v ? n.first + 1 : n.first;
            if (std::max(u, v) <= 1) stack[depth++] = far;
            if (std::min(u, v) <= 1) stack[depth++] = near;
            continue;
        }
        for (u32 i = n.first; i < n.first + n.count; ++i) {
            const Triangle& t = triangles_[i];
            if (!t.across && gone.has(t.zone)) continue;
            const DVec3 a = to_double(t.a), e1 = to_double(t.b) - a, e2 = to_double(t.c) - a, p = cross(d, e2);
            const double det = dot(e1, p);
            if (std::abs(det) < 1e-12) continue;
            const DVec3 s = from - a;
            const double u = dot(s, p) / det;
            if (u < -1e-9 || u > 1 + 1e-9) continue;
            const DVec3 q = cross(s, e1);
            const double v = dot(d, q) / det, when = dot(e2, q) / det;
            if (v < -1e-9 || u + v > 1 + 1e-9 || when < 0 || when > 1) continue;
            if (best && (when > best->when || (when == best->when && t.zone >= best->zone))) continue;  // the order of the tree must not matter
            const u32 zone = gone ? zone_at(t, to_float(from + d * when)) : t.zone;
            if (gone.has(zone)) continue;
            DVec3 normal = normalized(cross(e1, e2));
            if (dot(normal, d) > 0) normal = normal * -1.0;
            best = ShapeHit{when, to_float(normal), zone};
        }
    }
    return best;
}

}  // namespace ssg
