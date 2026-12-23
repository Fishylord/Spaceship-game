// The solid shape of a ship: convex bodies, each belonging to one zone. Shots, collisions, aiming and the component view
// all use it, so what is hit is what is seen. Made with the model by tools/models.ps1 and kept in the ship's shape.json.
#pragma once
#include "base/base.h"

namespace ssg {

struct ZoneSet {  // some zones of one ship, by their index
    static constexpr u32 kMost = 120;  // a corner of a model has seven bits for its zone
    u64 low{}, high{};
    bool has(u32 i) const { return i < 128 && ((i < 64 ? low >> i : high >> (i - 64)) & 1); }
    void add(u32 i) { (i < 64 ? low : high) |= u64(1) << (i & 63); }
    static ZoneSet first(u32 n) { return {n >= 64 ? ~u64(0) : (u64(1) << n) - 1, n <= 64 ? 0 : (u64(1) << (n - 64)) - 1}; }  // the first n of them
    explicit operator bool() const { return low || high; }
    friend ZoneSet operator|(ZoneSet a, ZoneSet b) { return {a.low | b.low, a.high | b.high}; }
    friend ZoneSet operator&(ZoneSet a, ZoneSet b) { return {a.low & b.low, a.high & b.high}; }
    ZoneSet without(ZoneSet o) const { return {low & ~o.low, high & ~o.high}; }
    auto operator<=>(const ZoneSet&) const = default;
};

struct ShapeHit {
    double when{};      // share of the path, 0 to 1
    Vec3 normal;        // against the path
    u32 zone{};         // index in ShipType::zones
};

class HitShape {
public:
    void add(Vec3 a, Vec3 b, Vec3 c, u32 zone) { triangles_.push_back({a, b, c, zone}); }
    // After the last add. With the boxes of the zones, a plate that lies across several is cut where the picture cuts it: a spot outside
    // the box of its own zone goes with the zone it is nearest to.
    void build(std::vector<std::pair<Vec3, Vec3>> zones = {});
    std::optional<ShapeHit> first(DVec3 from, DVec3 to, ZoneSet gone = {}) const;  // the first surface a path crosses, but for the zones that are gone
    bool empty() const { return triangles_.empty(); }
    struct Triangle { Vec3 a, b, c; u32 zone; bool across = false; };  // across: it reaches out of the box of its zone
    const std::vector<Triangle>& triangles() const { return triangles_; }

private:
    struct Node { Vec3 low, high; u32 first{}, count{}; };  // count 0: two nodes, at first and first + 1
    void split(u32 node, u32 begin, u32 end);
    u32 zone_at(const Triangle& t, Vec3 p) const;
    std::vector<Triangle> triangles_;
    std::vector<std::pair<Vec3, Vec3>> zones_;
    std::vector<Node> nodes_;
};

struct SolidBody { u32 zone{}; std::vector<Vec3> points; };  // convex

}  // namespace ssg
