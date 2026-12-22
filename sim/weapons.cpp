#include "sim/world.h"

namespace ssg {
namespace {

constexpr double kDt = kTickSeconds, kPi = 3.14159265358979323846, kRad = kPi / 180;
constexpr u32 kMostShots = 32768, kOwnerSafeTicks = 6, kLookTicks = 12, kMostPatches = 6000, kHealTicks = 6;

DVec3 flat(DVec3 v, DVec3 along) { return v - along * dot(v, along); }
double distance_to_box(Vec3 p, Vec3 low, Vec3 high) {
    const double x = std::max({double(low.x - p.x), 0.0, double(p.x - high.x)}), y = std::max({double(low.y - p.y), 0.0, double(p.y - high.y)}), z = std::max({double(low.z - p.z), 0.0, double(p.z - high.z)});
    return std::sqrt(x * x + y * y + z * z);
}
// How much of a line from p along unit d, up to `length`, lies inside a box.
double inside_box(DVec3 p, DVec3 d, double length, Vec3 low, Vec3 high) {
    double from = 0, to = length;
    const double ps[3] = {p.x, p.y, p.z}, ds[3] = {d.x, d.y, d.z}, a[3] = {low.x, low.y, low.z}, b[3] = {high.x, high.y, high.z};
    for (int i = 0; i < 3; ++i) {
        if (std::abs(ds[i]) < 1e-12) { if (ps[i] < a[i] || ps[i] > b[i]) return 0; continue; }
        double t0 = (a[i] - ps[i]) / ds[i], t1 = (b[i] - ps[i]) / ds[i];
        if (t0 > t1) std::swap(t0, t1);
        from = std::max(from, t0);
        to = std::min(to, t1);
    }
    return std::max(0.0, to - from);
}

}  // namespace

// ---- fire adjustment

// How far an acceleration carries a ship in t seconds, if pilots keep one up for about tau seconds. Starts as t*t/2.
static double pushed(double t, double tau) { return tau * tau * (std::exp(-t / tau) - 1 + t / tau); }

// Where something will be when a shot gets there, and how long that takes. The shot also needs time to reach the place it has moved to.
static std::pair<DVec3, double> meet(DVec3 p, DVec3 velocity, DVec3 accel, double speed, double tau) {
    DVec3 at = p;
    double t = length(p) / speed;
    for (int i = 0; i < 8; ++i) {
        const double before = t;
        at = p + velocity * t + accel * pushed(t, tau);
        t = length(at) / speed;
        if (t > 60 || std::abs(t - before) < 1e-9) break;
    }
    return {at, t};
}

Prediction predict(const Track& k, const WeaponType& weapon, const WeaponRules& rules) {
    const auto& a = rules.aim;
    auto carried = [&](double t) { return pushed(t, a.manoeuvre_memory_s); };
    Prediction p;
    const auto [at, t] = meet(k.to_target, k.velocity, k.accel, weapon.speed_mps, a.manoeuvre_memory_s);
    p.at = at;
    p.flight_s = t;
    const double range = std::max(1.0, length(p.at));
    const DVec3 line = p.at * (1 / range);
    p.right = normalized(cross(line, std::abs(line.y) > 0.95 ? DVec3{1, 0, 0} : DVec3{0, 1, 0}));
    p.up = cross(p.right, line);

    auto add = [&](DVec3 v) {  // a spread of this size and direction, seen across the line of fire
        const double r = dot(v, p.right), u = dot(v, p.up);
        p.rr += r * r;
        p.ru += r * u;
        p.uu += u * u;
    };
    auto add_round = [&](double s) { p.rr += s * s; p.uu += s * s; };
    // The target can push harder along some of its axes than others, so the area is stretched. One that is already
    // manoeuvring is expected to go on doing so.
    const double strongest = std::max({k.reach_mps2.x, k.reach_mps2.y, k.reach_mps2.z, 1e-6});
    const double evasion = a.evasion_calm + (a.evasion_jinking - a.evasion_calm) * std::min(1.0, length(k.accel) / strongest);
    const DVec3 axes[3] = {{1, 0, 0}, {0, 1, 0}, {0, 0, 1}};
    const double reach[3] = {k.reach_mps2.x, k.reach_mps2.y, k.reach_mps2.z};
    for (int i = 0; i < 3; ++i) add(rotate(k.target_rot, axes[i]) * (reach[i] * evasion * carried(t)));
    // Errors of the sensors, which shrink the longer the target is followed, and of our own movement.
    add_round(range * a.track_error_mrad * 1e-3 * (a.track_floor + (1 - a.track_floor) * std::exp(-k.track_s / a.track_settle_s)));
    add(flat(k.velocity, line) * (a.speed_error * t));
    add_round(range * k.own_turn_radps * a.own_turn_error);

    const double gun = range * weapon.spread_deg * kRad;
    const double rr = p.rr + gun * gun, uu = p.uu + gun * gun;
    const DVec3 seen = rotate(conjugate(k.target_rot), line), s = k.target_size;
    const double size = a.silhouette_fill * (std::abs(seen.x) * s.y * s.z + std::abs(seen.y) * s.x * s.z + std::abs(seen.z) * s.x * s.y);
    p.chance = 1 - std::exp(-size / (2 * kPi * std::sqrt(std::max(1e-9, rr * uu - p.ru * p.ru))));
    return p;
}

// ---- one tick

void Battle::run() {
    w_.flashes.clear();
    const auto& rigs = w_.rigs();
    const auto& moves = w_.last_moves();
    for (size_t i = 0; i < moves.size(); ++i) {
        const Ship* s = w_.reg.try_get<Ship>(moves[i].e);
        const auto type = s ? w_.catalog->ships.find(s->type) : w_.catalog->ships.end();
        if (type == w_.catalog->ships.end()) continue;
        const Move& m = moves[i];
        const Transform& t = w_.reg.get<Transform>(m.e);
        const DQuat rot0 = normalized(m.rot0), rot1 = normalized(to_double(t.rot));
        bodies_.push_back({&rigs[i], &m, &type->second, m.at0 - rotate(rot0, m.com_m), t.pos_m, rot0, rot1});
    }

    if (!w_.shots.empty()) {
        const auto strikes = jobs_.collect<Strike>(u32(w_.shots.size()), 256, Priority::High, [&](u32 begin, u32 end, std::vector<Strike>& out) {
            for (u32 i = begin; i < end; ++i) {
                const Shot& s = w_.shots[i];
                const WeaponType* weapon = w_.catalog->weapon(s.weapon);
                if (!weapon) continue;
                Strike best;
                best.touch.when = 2;
                for (u32 b = 0; b < bodies_.size(); ++b) {
                    const Body& o = bodies_[b];
                    if (o.rig->id == s.owner.id && (s.age < kOwnerSafeTicks || weapon->proximity_m > 0)) continue;
                    // In the target's own moving and turning frame, only the relative path is left, so nothing can slip through.
                    const DVec3 from = rotate(conjugate(o.rot0), s.pos_m - o.at0), to = rotate(conjugate(o.rot1), s.pos_m + s.velocity_mps * kDt - o.at1), path = to - from;
                    const double long2 = dot(path, path), closest = long2 > 0 ? std::clamp(-dot(from, path) / long2, 0.0, 1.0) : 0;
                    const double miss = length(from + path * closest), ball = o.type->radius_m;
                    if (miss > ball + weapon->proximity_m) continue;
                    const auto hit = touch(o, from, to);
                    if (hit && hit->when < best.touch.when) best = {i, b, *hit, from + path * hit->when, normalized(path), false};
                    if (weapon->proximity_m > 0 && ball < 60) {  // a fuse that looks ahead: bursts in front of the target, so that the cone covers it
                        const double r = weapon->proximity_m + 0.3 * ball, half = dot(from, path), c = dot(from, from) - r * r, inner = half * half - long2 * c;
                        const double when = c <= 0 ? 0 : inner > 0 && long2 > 0 ? (-half - std::sqrt(inner)) / long2 : 2;
                        if (when >= 0 && when <= 1 && when < best.touch.when && half <= 0) best = {i, b, {when, {}, 0}, from + path * when, normalized(path), true};
                    }
                }
                if (best.touch.when <= 1) out.push_back(best);
            }
        });
        std::vector<u8> gone(w_.shots.size());
        std::vector<Strike> in_time = strikes;
        std::ranges::stable_sort(in_time, [](const Strike& a, const Strike& b) { return a.touch.when < b.touch.when; });
        for (const Strike& s : in_time) { gone[s.shot] = 1; strike(s, gone); }
        size_t kept = 0;
        for (size_t i = 0; i < w_.shots.size(); ++i) {
            Shot& s = w_.shots[i];
            if (gone[i] == 1) continue;
            if (gone[i] == 0) s.pos_m = s.pos_m + s.velocity_mps * kDt;
            if (++s.age > s.life) {
                if (const WeaponType* t = w_.catalog->weapon(s.weapon); t && t->fragments) w_.flashes.push_back({Flash::Burst, 0, s.pos_m, {}, to_float(s.velocity_mps * 0.05), t->blast_radius_m, 0, t->colour});
                continue;
            }
            if (kept != i) w_.shots[kept] = s;
            ++kept;
        }
        w_.shots.resize(kept);
    }
    recover();
    shoot();
}

// The first thing the path meets: a turret that still stands, or the hull.
std::optional<Battle::Touch> Battle::touch(const Body& body, DVec3 from, DVec3 to) const {
    std::optional<Touch> best;
    if (const auto hull = body.type->shape.first(from, to)) best = Touch{hull->when, hull->normal, hull->zone};
    const DVec3 path = to - from;
    const double long2 = std::max(1e-12, dot(path, path));
    for (const auto e : body.rig->turrets) {
        const Turret& t = w_.reg.get<Turret>(e);
        if (t.health_frac <= 0 || t.index >= body.type->turrets.size()) continue;
        const TurretType& type = body.type->turrets[t.index];
        const TurretKind& kind = body.type->turret_kinds[type.kind];
        const DVec3 to_it = to_double(t.pos_m) - from;
        const DVec3 off = to_it - path * std::clamp(dot(to_it, path) / long2, 0.0, 1.0);
        if (dot(off, off) > double(kind.reach_m) * kind.reach_m) continue;
        const DQuat turn = normalized(to_double(turret_rotation(t.up, t.turn_deg))), back = conjugate(turn);
        const DVec3 a = rotate(back, from - to_double(t.pos_m)), b = rotate(back, to - to_double(t.pos_m));
        const auto hit = kind.shape.first(a, b);
        if (hit && (!best || hit->when < best->when)) best = Touch{hit->when, to_float(rotate(turn, to_double(hit->normal))), type.zone, e};
        if (kind.guns.empty()) continue;
        const DQuat tilt = rotation({t.raise_deg * kRad, 0, 0}), level = conjugate(tilt);  // the barrels tilt about their pivot
        const DVec3 pivot = to_double(kind.pivot);
        const auto barrel = kind.guns.first(rotate(level, a - pivot) + pivot, rotate(level, b - pivot) + pivot);
        if (barrel && (!best || barrel->when < best->when)) best = Touch{barrel->when, to_float(rotate(turn, rotate(tilt, to_double(barrel->normal)))), type.zone, e};
    }
    return best;
}

void Battle::strike(const Strike& hit, std::vector<u8>& gone) {
    Shot& s = w_.shots[hit.shot];
    const WeaponType& t = *w_.catalog->weapon(s.weapon);
    const Body& body = bodies_[hit.body];
    const double flown = s.age * kDt * t.speed_mps;
    const float scale = float(flown <= t.range_m ? 1 : std::max(0.5, 2 - flown / t.range_m));
    if (FireControl* f = w_.find_part<FireControl>(s.owner.id)) ++f->hits;
    const DVec3 place = body.at0 + (body.at1 - body.at0) * hit.touch.when + rotate(body.rot1, hit.at);
    if (hit.early || t.fragments) { burst(&body, place, s.velocity_mps, t, s, scale); return; }

    const Blow blow{t.type, t.pierce * scale, t.blast * scale, t.heat * scale, t.penetration_mm * scale, t.depth_m, t.blast_radius_m, t.fuse_depth_m, w_.catalog->rules.types[size_t(t.type)].shield * t.shield, w_.catalog->rules.types[size_t(t.type)].rip * t.rip, t.colour};
    if (hurt(body, hit.at, hit.along, hit.touch, blow, s.owner.id) == Outcome::Glanced) {
        const DVec3 n = rotate(body.rot1, to_double(hit.touch.normal)), surface = body.move->velocity, v = s.velocity_mps - surface;
        s.velocity_mps = surface + (v - n * (2 * dot(v, n))) * 0.5;
        s.pos_m = place + n * 0.05;
        s.owner = {};  // it can hit anyone now
        gone[hit.shot] = 2;
    }
}

// Which side of the shield covers a place: an index into Shield::kEnergy.
u32 Battle::facing_of(const Body& body, const Shield& s, DVec3 at) const {
    const double x = at.x / body.type->width_m, y = at.y / body.type->height_m, z = at.z / body.type->length_m;
    if (s.facings == 2) return z >= 0;
    if (s.facings < 6) return 0;
    if (std::abs(z) >= std::max(std::abs(x), std::abs(y))) return z >= 0;
    return std::abs(x) >= std::abs(y) ? (x > 0 ? 3 : 2) : y > 0 ? 4 : 5;
}

// ---- the net: a honeycomb of patches over the hull. Only worn and broken ones are kept, in order, so that finding one is quick.

namespace {
auto net_key(const NetCell& c) { return std::tuple(c.ship.id, c.side, c.r, c.q); }
constexpr const char* kSides[6]{"fore", "aft", "port", "starboard", "dorsal", "ventral"};
}  // namespace

NetCell* Battle::patch(u64 ship, i32 side, i32 q, i32 r) {
    const auto key = std::tuple(ship, side, r, q);
    const auto c = std::ranges::lower_bound(w_.net, key, {}, net_key);
    return c != w_.net.end() && net_key(*c) == key ? &*c : nullptr;
}

// The patch, stored from now on. Nothing where there is no hull under it: the net ends there. Other pointers into the net are void afterwards.
NetCell* Battle::patch_or_new(const Body& body, i32 side, i32 q, i32 r, float cell_m, Vec3 near) {
    if (NetCell* c = patch(body.rig->id, side, q, r)) return c;
    const NetFrame& f = net_frame(side);
    const Vec3 middle = net_middle(side, q, r, cell_m) + f.out * dot(near, f.out), reach = f.out * (cell_m * 3);
    const auto hull = body.type->shape.first(to_double(middle + reach), to_double(middle - reach));
    if (!hull) return nullptr;
    const auto lies = [&](const NetCell& c) { return c.ship.id == body.rig->id; };
    if (w_.net.size() >= kMostPatches && std::ranges::count_if(w_.net, lies) >= i64(kMostPatches)) return nullptr;
    const NetCell made{{body.rig->id}, side, q, r, middle + reach * float(1 - 2 * hull->when), hull->normal, 1, 0};
    return &*w_.net.insert(std::ranges::lower_bound(w_.net, net_key(made), {}, net_key), made);
}

// From which side the net is laid where a shot lands. Close to patches that are worn already it is theirs, so that small gear on
// the hull does not split a hole; elsewhere the hull around the spot decides.
i32 Battle::net_side(const Body& body, DVec3 at, DVec3 along, Vec3 normal, float cell_m) {
    const Vec3 spot = to_float(at);
    i32 best = -1;
    float nearest = 1.6f * cell_m;
    for (i32 side = 0; side < 6; ++side) {
        const auto [q, r] = net_index(side, spot, cell_m);
        for (i32 i = -1; i < 6; ++i)
            if (const NetCell* c = patch(body.rig->id, side, q + (i < 0 ? 0 : kNetWays[i][0]), r + (i < 0 ? 0 : kNetWays[i][1])))
                if (const float d = length(c->at - spot); d < nearest) { nearest = d; best = side; }
    }
    if (best >= 0) return best;
    const DVec3 across = normalized(cross(along, std::abs(along.y) < 0.9 ? DVec3{0, 1, 0} : DVec3{1, 0, 0})), up = cross(across, along);
    Vec3 sum = normal;
    for (const auto& [x, y] : {std::pair{1.0, 0.0}, {-1.0, 0.0}, {0.0, 1.0}, {0.0, -1.0}}) {
        const DVec3 a = at + (across * x + up * y) * double(cell_m);
        if (const auto hull = body.type->shape.first(a - along * (2.0 * cell_m), a + along * (2.0 * cell_m))) sum = sum + hull->normal;
    }
    float most = -1e9f;
    for (i32 side = 0; side < 6; ++side) if (const float d = dot(sum, net_frame(side).out); d > most) { most = d; best = side; }
    return best;
}

// A shield is a net. Its sides have their energy, and every patch holds only so much for its area. A patch that is worn through is a hole:
// shots fly through it to the armour, however much energy is left. Returns the share that gets through.
float Battle::through_shield(const Body& body, DVec3 at, DVec3 along, Vec3 normal, const Blow& blow, float amount) {
    Shield* s = w_.reg.try_get<Shield>(body.rig->e);
    if (!s || s->strength <= 0 || amount <= 0) return 1;
    const u32 facing = facing_of(body, *s, at);
    float& energy = s->*Shield::kEnergy[facing];
    s->*Shield::kQuiet[facing] = 0;
    if (energy <= 0) return 1;
    const auto& net = w_.catalog->rules.net;
    const u64 ship = body.rig->id;
    const float cell = net.cell_size(body.type->radius_m), holds = s->per_m2 * 0.8660254f * cell * cell * (net.weak_hold + (1 - net.weak_hold) * energy / s->strength);
    const Vec3 spot = to_float(at);
    const i32 side = net_side(body, at, along, normal, cell);
    const auto [q0, r0] = net_index(side, spot, cell);
    const NetCell* here = patch(ship, side, q0, r0);
    const float left = here ? here->whole : 1, leak = std::clamp(1 - left / std::max(0.01f, net.thin), 0.f, 1.f);

    const bool old_hole = std::ranges::any_of(w_.net, [&](const NetCell& c) { return c.ship.id == ship && c.whole <= 0 && length(c.at - spot) < 12 * cell; });

    // Wears one patch down and returns what it could not hold.
    bool torn = false;
    auto pull = [&](i32 q, i32 r, float load) {
        if (load <= 0) return 0.f;
        NetCell* c = patch_or_new(body, side, q, r, cell, spot);
        if (!c || c->whole <= 0) return load;
        c->quiet_s = 0;
        const float taken = std::min(load, c->whole * holds);
        c->whole -= taken / holds;
        if (c->whole < 0.02f) { c->whole = 0; torn = true; }
        return load - taken;
    };
    float drain = amount * (1 - leak) * blow.shield, taken = std::min(energy, drain);
    if (leak < 1) {
        energy -= taken;
        if (blow.heat > 0) s->heat = std::min(1.f, s->heat + w_.catalog->rules.heat.shield_heat * blow.heat * (1 - leak) * blow.shield / s->strength);
        // The patch that is hit carries most of it and its neighbours the rest. What breaks passes its load outwards, ring by ring, as far as there is net.
        const float load = taken * blow.rip;
        float rest = pull(q0, r0, load * (1 - net.share)) + load * net.share;
        for (i32 ring = 1; ring <= 16 && rest > 0; ++ring) {
            std::vector<std::pair<i32, i32>> live;
            i32 q = q0 + kNetWays[4][0] * ring, r = r0 + kNetWays[4][1] * ring;
            for (const auto& way : kNetWays) for (i32 i = 0; i < ring; ++i, q += way[0], r += way[1]) if (const NetCell* c = patch_or_new(body, side, q, r, cell, spot); c && c->whole > 0) live.emplace_back(q, r);
            float on = 0;
            for (const auto& [a, b] : live) on += pull(a, b, rest / float(live.size()));
            if (!live.empty()) rest = on;
            else if (ring == 1 && !torn) { rest = 0; break; }  // a speck of hull: nothing to share it with
        }
    }
    if (leak > 0)  // what flies through close to the rim catches on it
        for (const auto& way : kNetWays) {
            const Vec3 to = net_middle(side, q0 + way[0], r0 + way[1], cell) - net_middle(side, q0, r0, cell);
            const float border = 0.5f - dot(spot - net_middle(side, q0, r0, cell), to) / (cell * cell);
            pull(q0 + way[0], r0 + way[1], amount * leak * blow.shield * blow.rip * net.edge_rip * std::clamp(1 - border / std::max(0.01f, net.edge_reach), 0.f, 1.f));
        }

    // The whole section waits before it heals. That is what keeps a hole open under steady fire.
    const i32 wide = std::clamp(i32(net.section_cells), 0, 12);
    for (i32 r = -wide; r <= wide; ++r) {
        const i32 from = std::max(-wide, -r - wide), to = std::min(wide, -r + wide);
        for (auto c = std::ranges::lower_bound(w_.net, std::tuple(ship, side, r0 + r, q0 + from), {}, net_key); c != w_.net.end() && net_key(*c) <= std::tuple(ship, side, r0 + r, q0 + to); ++c) c->quiet_s = 0;
    }
    if (torn && !old_hole) w_.emit("shield.torn", ship, {{"facing", kSides[side]}, {"right_m", std::round(spot.x)}, {"up_m", std::round(spot.y)}, {"fwd_m", std::round(-spot.z)}});
    if (energy <= 0) w_.emit("shield.down", ship, {{"facing", kSides[facing]}});
    return drain > 0 ? leak + (1 - leak) * (1 - taken / drain) : leak;
}

// Torn cloth grows back from its rim: a patch heals only as far as its neighbours hold it, so wide holes close ring by ring.
void Battle::grow_net() {
    if (w_.net.empty()) return;
    const auto& net = w_.catalog->rules.net;
    constexpr float dt = float(kDt) * kHealTicks;
    std::vector<float> healed(w_.net.size());
    std::vector<u8> gone(w_.net.size());
    const Body* body = nullptr;
    for (size_t i = 0; i < w_.net.size(); ++i) {
        NetCell& c = w_.net[i];
        if (!body || body->rig->id != c.ship.id) { const auto o = std::ranges::find_if(bodies_, [&](const Body& b) { return b.rig->id == c.ship.id; }); body = o == bodies_.end() ? nullptr : &*o; }
        Shield* s = body ? w_.reg.try_get<Shield>(body->rig->e) : nullptr;
        if (!s || s->strength <= 0 || s->mend) { gone[i] = 1; continue; }
        if ((w_.tick + c.ship.id) % kHealTicks) continue;
        c.quiet_s += dt;
        float& energy = s->*Shield::kEnergy[facing_of(*body, *s, to_double(c.at))];
        if (c.quiet_s < net.heal_wait_s || energy <= 0) continue;
        float held = 0;
        for (const auto& way : kNetWays) { const NetCell* n = patch(c.ship.id, c.side, c.q + way[0], c.r + way[1]); held += !n || n->whole >= 0.5f; }
        const float rate = net.heal_per_s * std::max({0.02f, held / 6, c.whole}) * (1 - 0.7f * s->heat) * std::sqrt(energy / s->strength);
        healed[i] = std::min(1 - c.whole, rate * dt);
        const float cell = net.cell_size(body->type->radius_m);
        energy = std::max(0.f, energy - healed[i] * s->per_m2 * 0.8660254f * cell * cell * net.heal_cost);
    }
    size_t kept = 0;
    for (size_t i = 0; i < w_.net.size(); ++i) {
        w_.net[i].whole += healed[i];
        if (gone[i] || w_.net[i].whole >= 0.9999f) continue;
        if (kept != i) w_.net[kept] = w_.net[i];
        ++kept;
    }
    w_.net.resize(kept);
}

entt::entity Battle::zone_at(const Body& body, Vec3 p) const {
    entt::entity best = entt::null;
    double nearest = 1e30;
    for (const auto z : body.rig->zones) {
        const Zone& zone = w_.reg.get<Zone>(z);
        const double d = distance_to_box(p, zone.low, zone.high);
        if (d < nearest) { nearest = d; best = z; }
    }
    return best;
}

entt::entity Battle::zone_of(const Body& body, u32 index) const {
    const auto& zones = body.rig->zones;
    if (index >= body.type->zones.size()) return entt::null;
    const std::string& id = body.type->zones[index].id;
    if (index < zones.size() && w_.reg.get<Name>(zones[index]).id == id) return zones[index];
    for (const auto z : zones) if (w_.reg.get<Name>(z).id == id) return z;
    return entt::null;
}

void Battle::hurt_turret(const Body& body, entt::entity turret, float amount) {
    Turret& t = w_.reg.get<Turret>(turret);
    if (t.health_frac <= 0 || amount <= 0) return;
    t.health_frac = std::max(0.f, t.health_frac - amount / std::max(0.1f, t.hp_max));
    if (t.health_frac > 0) return;
    t.turn_dps = t.raise_dps = 0;
    const float size = t.index < body.type->turrets.size() ? body.type->turret_kinds[body.type->turrets[t.index].kind].reach_m : 1;
    w_.flashes.push_back({Flash::Burst, body.rig->id, to_double(t.pos_m + t.up * (size * 0.3f)), t.up, {}, size * 0.8f, 1, 0xffa050});
    w_.emit("turret.destroyed", body.rig->id, {{"turret", w_.reg.get<Name>(turret).id}, {"kind", t.kind}});
}

void Battle::hurt_part(const Body& body, entt::entity part, float amount) {
    const float hp = std::max(0.1f, body.type->engine_hp);
    if (Engine* e = w_.reg.try_get<Engine>(part)) {
        if (e->health_frac <= 0) return;
        e->health_frac = std::max(0.f, e->health_frac - amount / (e->thruster ? hp * 0.5f : hp));
        if (e->health_frac <= 0 && !e->thruster) w_.emit("engine.disabled", w_.reg.get<Parent>(part).owner.id ? w_.id_of(w_.path_of(body.rig->id) + "/engines/" + w_.reg.get<Name>(part).id) : 0, {{"cause", "destroyed"}});
    } else if (Gun* g = w_.reg.try_get<Gun>(part)) g->health_frac = std::max(0.f, g->health_frac - amount / std::max(0.1f, g->hp_max));
}

void Battle::wound(const Body& body, entt::entity zone, float amount) {
    if (zone == entt::null || amount <= 0) return;
    Zone& z = w_.reg.get<Zone>(zone);
    Hull& hull = w_.reg.get<Hull>(body.rig->e);
    const float lost = std::min(z.structure, amount);
    z.structure -= lost;
    hull.structure = std::max(0.f, hull.structure - lost);
    if (lost > 0 && z.structure <= 0) {  // gutted: nothing inside it works any more
        w_.emit("zone.gutted", body.rig->id, {{"zone", w_.reg.get<Name>(zone).id}});
        for (const auto* list : {&body.rig->engines, &body.rig->guns})
            for (const auto p : *list) {
                const Engine* e = w_.reg.try_get<Engine>(p);
                if (distance_to_box(e ? e->pos_m : w_.reg.get<Gun>(p).pos_m, z.low, z.high) < 0.02 * body.type->length_m && zone_at(body, e ? e->pos_m : w_.reg.get<Gun>(p).pos_m) == zone) hurt_part(body, p, 1e9f);
            }
        for (const auto p : body.rig->turrets) {
            const Turret& t = w_.reg.get<Turret>(p);
            if (t.index < body.type->turrets.size() && zone_of(body, body.type->turrets[t.index].zone) == zone) hurt_turret(body, p, 1e9f);
        }
    }
    if (hull.structure <= 0 && !hull.destroyed) {
        hull.destroyed = true;
        for (const auto* list : {&body.rig->engines, &body.rig->guns}) for (const auto p : *list) {
            if (Engine* e = w_.reg.try_get<Engine>(p)) e->health_frac = 0;
            else w_.reg.get<Gun>(p).health_frac = 0;
        }
        for (const auto p : body.rig->turrets) { Turret& t = w_.reg.get<Turret>(p); t.health_frac = t.turn_dps = t.raise_dps = 0; }
        w_.emit("ship.destroyed", body.rig->id);
        w_.flashes.push_back({Flash::Lost, body.rig->id, {}, {}, {}, body.type->radius_m, 1, 0xffa050});
    }
}

// One hit on the hull at a point of the ship's frame. `along` is the direction of flight as the ship sees it.
Battle::Outcome Battle::hurt(const Body& body, DVec3 at, DVec3 along, const Touch& touch, Blow b, u64 cause) {
    const Vec3 normal = touch.normal;
    const WeaponRules& rules = w_.catalog->rules;
    const float whole = b.pierce + b.blast + b.heat;
    auto flash = [&](Flash::Kind kind, float size, float heat) { w_.flashes.push_back({kind, body.rig->id, at, normal, {}, size, heat, b.colour}); };
    const float size = std::cbrt(std::max(0.2f, whole) / 10) * 0.8f;
    const float share = through_shield(body, at, along, normal, b, whole);
    if (share < 1) flash(Flash::Shield, size * 2.5f, 0);
    if (share <= 0.001f) return Outcome::Shielded;
    b.pierce *= share;
    b.blast *= share;
    b.heat *= share;

    if (touch.turret != entt::null) {  // it takes the whole blow: nothing behind it is touched
        flash(Flash::Hull, size, std::clamp((b.heat * 2 + whole * 0.3f) / 10, 0.2f, 3.f));
        hurt_turret(body, touch.turret, b.pierce + b.blast + b.heat);
        w_.emit("weapon.hit", body.rig->id, {{"by", cause ? w_.path_of(cause) : ""}, {"type", damage_type_names()[size_t(b.type)]}, {"zone", body.type->zones[touch.zone].id}, {"turret", w_.reg.get<Name>(touch.turret).id},
                                             {"health_frac", w_.reg.get<Turret>(touch.turret).health_frac}});
        return Outcome::Stopped;
    }
    const entt::entity hit = zone_of(body, touch.zone);
    if (hit == entt::null) return Outcome::Stopped;
    Zone& z = w_.reg.get<Zone>(hit);

    // Plasma warms the plate where it lands. A hot plate is soft; past its melting point it thins.
    const auto& heat = rules.heat;
    if (b.heat > 0) {
        const Vec3 s = z.high - z.low;
        const float patch = std::clamp(std::sqrt(std::max({s.x * s.y, s.x * s.z, s.y * s.z})), 1.f, heat.patch_m);
        z.temperature_k += heat.kelvin_per_heat * b.heat / (std::max(0.5f, z.armour_max_mm) * patch);
        if (z.temperature_k > heat.melt_k) {
            const float over = z.temperature_k - heat.melt_k;
            z.temperature_k = heat.melt_k;
            if (z.armour_mm > 0) z.armour_mm = std::max(0.f, z.armour_mm - z.armour_max_mm * over / heat.melt_whole_plate_k);
            wound(body, hit, b.heat * (1 - z.armour_mm / std::max(0.5f, z.armour_max_mm)));  // the walls behind burn
        }
    }

    const float soft = 1 - heat.soft_share * std::clamp((z.temperature_k - heat.soften_k) / (heat.melt_k - heat.soften_k), 0.f, 1.f);
    const float plate = z.structure > 0 ? z.armour_mm * soft : 0;  // a gutted zone no longer stops anything
    const float slant = std::max(0.17f, float(-dot(along, to_double(normal))));
    const float f = plate <= 0 || b.penetration_mm >= 3 * plate ? 1.f : std::clamp((b.penetration_mm / (plate / slant) - 0.8f) / 0.4f, 0.f, 1.f);
    if (rules.types[size_t(b.type)].ricochets && slant < 0.342f && b.penetration_mm < 3 * plate) {  // more than 70 degrees off
        flash(Flash::Ricochet, size, 0);
        return Outcome::Glanced;
    }
    flash(Flash::Hull, size, std::clamp((b.heat * 2 + whole * 0.3f) / 10, 0.2f, 3.f));
    wound(body, hit, (b.pierce + b.blast) * (1 - f) * 0.1f);  // chips the outside

    const double depth = b.depth_m * f;
    if (b.pierce > 0 && f > 0 && depth > 0) {
        for (const auto e : body.rig->zones) {
            const Zone& one = w_.reg.get<Zone>(e);
            if (const double in = inside_box(at, along, depth, one.low, one.high); in > 0) wound(body, e, float(b.pierce * f * in / b.depth_m / f));  // what leaves the far side is wasted
        }
        const double reach = std::clamp(body.type->length_m * 0.04, 0.4, 40.0);
        for (const auto* list : {&body.rig->engines, &body.rig->guns})
            for (const auto p : *list) {
                const Engine* e = w_.reg.try_get<Engine>(p);
                const DVec3 to = to_double(e ? e->pos_m : w_.reg.get<Gun>(p).pos_m) - at;
                if (length(to - along * std::clamp(dot(to, along), 0.0, depth)) < reach) hurt_part(body, p, b.pierce * f);
            }
    }
    if (b.blast > 0) {
        // Bursts inside if it got through; otherwise on the plate, where most of it is lost.
        const DVec3 centre = at + along * (b.fuse_depth_m * f);
        const float power = b.blast * (0.25f + 0.75f * f);
        std::vector<std::pair<entt::entity, float>> near;
        float sum = 0;
        for (const auto e : body.rig->zones) {
            const Zone& one = w_.reg.get<Zone>(e);
            const float close = 1 - float(distance_to_box(to_float(centre), one.low, one.high)) / b.radius_m;
            if (close > 0) { near.emplace_back(e, close); sum += close; }
        }
        for (const auto& [e, close] : near) wound(body, e, power * close / sum);
        for (const auto* list : {&body.rig->engines, &body.rig->guns})
            for (const auto p : *list) {
                const Engine* e = w_.reg.try_get<Engine>(p);
                const float close = 1 - float(length(to_double(e ? e->pos_m : w_.reg.get<Gun>(p).pos_m) - centre)) / b.radius_m;
                if (close > 0) hurt_part(body, p, power * close * 0.5f);
            }
        for (const auto p : body.rig->turrets) {
            const float close = 1 - float(length(to_double(w_.reg.get<Turret>(p).pos_m) - centre)) / b.radius_m;
            if (close > 0) hurt_turret(body, p, power * close * 0.5f);
        }
        w_.flashes.push_back({Flash::Burst, body.rig->id, at, normal, {}, b.radius_m * 0.6f, 1, b.colour});
    }
    w_.emit("weapon.hit", body.rig->id, {{"by", cause ? w_.path_of(cause) : ""}, {"type", damage_type_names()[size_t(b.type)]}, {"zone", w_.reg.get<Name>(hit).id}, {"through", std::round(f * 100) / 100},
                                         {"hull_frac", w_.reg.get<Hull>(body.rig->e).structure / std::max(1.f, w_.reg.get<Hull>(body.rig->e).structure_max)}});
    return Outcome::Stopped;
}

// A shell that goes off in the open: a blast all round and a cone of fragments forwards, each one followed on its own.
void Battle::burst(const Body* by, DVec3 at, DVec3 velocity, const WeaponType& t, const Shot& shot, float scale) {
    const DVec3 drift = by ? by->move->velocity : DVec3{};
    const DVec3 ahead = length(velocity - drift) > 1 ? normalized(velocity - drift) : DVec3{0, 0, -1};
    w_.flashes.push_back({Flash::Burst, 0, at, to_float(ahead), to_float(drift + (velocity - drift) * 0.04), t.blast_radius_m * 0.7f, 1, t.colour});
    if (t.fragments) w_.flashes.push_back({Flash::Cone, 0, at, to_float(ahead), to_float(drift + (velocity - drift) * 0.04), t.proximity_m * 1.5f, std::tan(t.cone_deg * float(kRad)), t.colour});
    const float shield = w_.catalog->rules.types[size_t(t.type)].shield * t.shield, rip = w_.catalog->rules.types[size_t(t.type)].rip * t.rip;
    const auto [right, up] = sideways(ahead);
    for (const Body& o : bodies_) {
        const DVec3 local = rotate(conjugate(o.rot1), at - o.at1);
        const double reach = std::max(double(t.blast_radius_m), t.proximity_m * 3.0);
        if (length(local) > o.type->radius_m + reach) continue;
        if (t.blast > 0) {
            double nearest = 1e30;
            for (const auto z : o.rig->zones) { const Zone& one = w_.reg.get<Zone>(z); nearest = std::min(nearest, distance_to_box(to_float(local), one.low, one.high)); }
            if (nearest < t.blast_radius_m && length(local) > 0) {
                const DVec3 inwards = local * (-1 / length(local));
                const auto wall = touch(o, local, local + inwards * (o.type->radius_m + t.blast_radius_m));
                const DVec3 where = wall ? local + inwards * (wall->when * (o.type->radius_m + t.blast_radius_m)) : local;
                hurt(o, where, inwards, wall ? *wall : Touch{0, to_float(inwards * -1.0), 0}, {t.type, 0, t.blast * scale * float(1 - nearest / t.blast_radius_m), 0, t.penetration_mm, 0, t.blast_radius_m, 0, shield, rip, t.colour}, shot.owner.id);
            }
        }
        for (u32 i = 0; i < t.fragments; ++i) {
            // Evenly over the cap of the cone.
            const double c = 1 - random_unit(w_.seed, shot.id, Stream::Spread, w_.tick, 2 * i) * (1 - std::cos(t.cone_deg * kRad)), s = std::sqrt(std::max(0.0, 1 - c * c));
            const double turn = 2 * kPi * random_unit(w_.seed, shot.id, Stream::Spread, w_.tick, 2 * i + 1);
            const DVec3 way = rotate(conjugate(o.rot1), ahead * c + right * (s * std::cos(turn)) + up * (s * std::sin(turn)));
            const double closest = std::max(0.0, -dot(local, way));
            if (length(local + way * closest) > o.type->radius_m) continue;
            if (const auto wall = touch(o, local, local + way * reach))
                hurt(o, local + way * (wall->when * reach), way, *wall, {DamageType::Flak, t.fragment_damage * scale, 0, 0, t.fragment_mm, 1, 0, 0, shield, rip, t.colour}, shot.owner.id);
        }
    }
}

void Battle::recover() {
    const auto& heat = w_.catalog->rules.heat;
    grow_net();
    for (const Body& o : bodies_) {
        for (const auto e : o.rig->zones) {
            Zone& z = w_.reg.get<Zone>(e);
            if (z.temperature_k <= 300) continue;
            const float hot = z.temperature_k - 300, time = heat.cool_s * std::sqrt(std::max(1.f, z.armour_max_mm / 5));  // thick plates cool slowly
            z.temperature_k = hot < 1 ? 300 : 300 + hot * std::exp(float(-kDt) / time);
        }
        Shield* s = w_.reg.try_get<Shield>(o.rig->e);
        if (!s) continue;
        s->heat = std::max(0.f, s->heat - float(kDt) / heat.shield_cool_s);
        s->mend = false;
        const Hull* hull = w_.reg.try_get<Hull>(o.rig->e);
        std::vector<float*> low;  // only sides that have been left alone for a while
        for (u32 i = 0; i < std::min(6u, s->facings); ++i) {
            float& quiet = s->*Shield::kQuiet[i];
            quiet = std::min(1e3f, quiet + float(kDt));
            if (quiet >= s->delay_s && s->*Shield::kEnergy[i] < s->strength) low.push_back(&(s->*Shield::kEnergy[i]));
        }
        if (hull && hull->destroyed) continue;
        for (float* f : low) *f = std::min(s->strength, *f + s->recharge_per_s * (1 - s->heat) * float(kDt) / float(low.size()));
    }
}

void Battle::shoot() {
    const WeaponRules& rules = w_.catalog->rules;
    const auto& a = rules.aim;
    // What the search for targets needs, packed closely: with 1,200 armed ships it looks at a hundred thousand pairs a tick.
    struct Seen { DVec3 at; double radius; u32 side; bool dead; };
    std::vector<Seen> seen;
    std::vector<std::string_view> sides;
    std::unordered_map<u64, u32> by_id;
    for (const Body& b : bodies_) {
        const std::string& side = w_.reg.get<Ship>(b.rig->e).side;
        const auto it = std::ranges::find(sides, std::string_view(side));
        seen.push_back({b.move->at1, b.type->radius_m, u32(it - sides.begin()), w_.reg.get<Hull>(b.rig->e).destroyed});
        if (it == sides.end()) sides.push_back(side);
        by_id.emplace(b.rig->id, u32(seen.size() - 1));
    }
    for (u32 mine = 0; mine < bodies_.size(); ++mine) {
        const Body& me = bodies_[mine];
        FireControl* fc = w_.reg.try_get<FireControl>(me.rig->e);
        if (!fc) continue;
        const bool armed = me.rig->guns.empty() && !me.rig->turrets.empty() && me.type->armed();
        if (me.rig->guns.empty() && !armed) continue;
        const WeaponType* weapon = nullptr;
        size_t alive = 0;
        for (const auto g : me.rig->guns) {
            Gun& gun = w_.reg.get<Gun>(g);
            gun.wait_s = std::max(float(-kDt), gun.wait_s - float(kDt));  // a little below zero, so that no time is lost between shots
            if (gun.health_frac > 0) { ++alive; if (!weapon) weapon = w_.catalog->weapon(gun.weapon); }
        }
        if (armed)  // the longest gun that is chosen and still stands does the reckoning
            for (const auto e : me.rig->turrets) {
                const Turret& t = w_.reg.get<Turret>(e);
                const WeaponType* one = t.health_frac > 0 && t.index < me.type->turrets.size() ? w_.catalog->weapon(me.type->turret_kinds[me.type->turrets[t.index].kind].weapon) : nullptr;
                if (one && (fc->chosen.empty() || fc->chosen == one->id)) { ++alive; if (!weapon || one->range_m > weapon->range_m) weapon = one; }
            }
        if (!weapon || !alive) { fc->solved = false; fc->target = {}; fc->locked = false; if (armed) run_turrets(me, *fc, nullptr, nullptr); continue; }

        const DVec3 nose = armed && fc->looking && length(fc->look) > 1 ? normalized(to_double(fc->look)) : rotate(me.rot1, DVec3{0, 0, -1}), own_v = me.move->velocity;
        // The target: whoever of another side is closest to the line of fire. The one we have is kept a little longer.
        // Each ship looks round five times a second, not all in the same tick; in between it only follows the target it has.
        const Body* target = nullptr;
        double best = a.find_deg * kRad;
        const double range = weapon->range_m * a.range_factor;
        auto consider = [&](u32 i, bool held) {
            const Seen& o = seen[i];
            if (o.side == seen[mine].side || o.dead) return;
            const DVec3 d = o.at - seen[mine].at;
            const double far2 = dot(d, d), most = range + o.radius;
            if (far2 > most * most || far2 < 1) return;
            const double off = std::acos(std::clamp(dot(d, nose) / std::sqrt(far2), -1.0, 1.0));
            if (off < (held ? a.keep_deg * kRad : best) && (!target || off * (held ? 0.6 : 1) < best)) { target = &bodies_[i]; best = off * (held ? 0.6 : 1); }
        };
        const auto held = by_id.find(fc->target.id);
        if (fc->locked) {  // the pilot's own choice stays, wherever the ship points, until it is gone or far away
            if (held != by_id.end() && !seen[held->second].dead && length(seen[held->second].at - seen[mine].at) < weapon->range_m * rules.turrets.lock_range_factor + seen[held->second].radius) target = &bodies_[held->second];
            else { fc->locked = false; w_.emit("target.lost", me.rig->id, {{"target", held == by_id.end() ? "" : w_.path_of(fc->target.id)}}); }
        } else if (held != by_id.end()) consider(held->second, true);
        if (!fc->locked && (w_.tick + me.rig->id) % kLookTicks == 0)
            for (u32 i = 0; i < seen.size(); ++i) if (held == by_id.end() || i != held->second) consider(i, false);
        fc->solved = false;
        std::optional<Prediction> guess;
        if (!target) { fc->target = {}; fc->track_s = 0; fc->chance = 0; }
        else {
            const DVec3 v = target->move->velocity;
            if (fc->target.id != target->rig->id) { fc->target = {target->rig->id}; fc->track_s = 0; fc->seen_accel = {}; }
            else {
                const DVec3 raw = (v - fc->seen_velocity) * (1 / kDt);
                fc->seen_accel = fc->seen_accel + (to_float(raw) - fc->seen_accel) * float(std::min(1.0, kDt / a.accel_smooth_s));
                fc->track_s = std::min(1000.f, fc->track_s + float(kDt));
            }
            fc->seen_velocity = v;
            DVec3 reach;
            if (const Handling* h = w_.reg.try_get<Handling>(target->rig->e)) reach = {h->side_mps2, std::max(h->up_mps2, h->down_mps2), std::max(h->fwd_mps2, h->rev_mps2)};
            const ShipType& t = *target->type;
            // On a big ship the computer works with the spot the pilot points at, not with the middle of the ship.
            DVec3 spot;
            bool spot_found = false;
            if (armed && fc->looking) {  // the pilot points at a place where the target is now; the lead comes on top
                const DVec3 from = rotate(conjugate(target->rot1), me.move->at1 - target->at1), ray = rotate(conjugate(target->rot1), nose * (length(target->move->at1 - me.move->at1) + t.radius_m));
                if (const auto hull = touch(*target, from, from + ray)) { spot = target->at1 + rotate(target->rot1, from + ray * hull->when) - target->move->at1; spot_found = true; }
            } else if (t.radius_m > 60) {
                const double far = length(target->move->at1 - me.move->at1) + t.radius_m, time = far / weapon->speed_mps;
                const DVec3 from = rotate(conjugate(target->rot1), me.move->at1 - target->at1), ray = rotate(conjugate(target->rot1), nose * far - (v - own_v) * time);
                if (const auto hull = touch(*target, from, from + ray)) spot = target->at1 + rotate(target->rot1, from + ray * hull->when) - target->move->at1;
            }
            guess = predict({target->move->at1 + spot - me.move->at1, v - own_v, to_double(fc->seen_accel), reach, target->rot1, {t.width_m, t.height_m, t.length_m}, length(me.move->spin), fc->track_s}, *weapon, rules);
            fc->solved = guess->flight_s * weapon->speed_mps <= 1.5 * weapon->range_m;
            fc->lead = to_float(guess->at);
            fc->flight_s = float(guess->flight_s);
            // Only worth something if the nose is close enough for the guns to swing onto it.
            if (armed) {  // turrets add the same lead to wherever the pilot looks: chance falls with how far that is off the hull
                const DVec3 line = target->move->at1 - me.move->at1;
                const double off = spot_found ? 0 : length(flat(line, nose)) - t.radius_m * 0.3, wide = std::sqrt((guess->rr + guess->uu) / 2) + 0.01 * length(line);
                fc->in_reach = off <= 0;
                fc->chance = fc->solved ? float(guess->chance * (off <= 0 ? 1 : std::exp(-off * off / (2 * wide * wide)))) : 0;
            } else {
                const double off = std::atan2(length(cross(nose, guess->at)), dot(nose, guess->at)), most = std::max(1e-6, weapon->swing_deg * kRad);
                fc->in_reach = off <= most;
                fc->chance = fc->solved ? float(guess->chance * std::clamp(1 - (off - most) / (0.5 * most), 0.0, 1.0)) : 0;
            }
            fc->area_rr = float(guess->rr);
            fc->area_ru = float(guess->ru);
            fc->area_uu = float(guess->uu);
        }

        if (armed) { run_turrets(me, *fc, target, guess ? &*guess : nullptr); continue; }
        fc->gap_s = std::max(float(-kDt), fc->gap_s - float(kDt));
        if (!fc->firing) continue;
        for (size_t tries = 0; tries < me.rig->guns.size() && fc->gap_s <= 0; ++tries) {  // the barrels take turns
            const entt::entity e = me.rig->guns[fc->next_gun++ % me.rig->guns.size()];
            Gun& gun = w_.reg.get<Gun>(e);
            const WeaponType* t = w_.catalog->weapon(gun.weapon);
            if (!t || gun.health_frac <= 0 || gun.wait_s > 0 || w_.shots.size() >= kMostShots) continue;
            const u64 id = w_.next_shot_++;
            auto bell = [&](u32 n) {  // two independent draws from a bell curve
                const double r = std::sqrt(-2 * std::log(1 - random_unit(w_.seed, id, Stream::Spread, w_.tick, n))), turn = 2 * kPi * random_unit(w_.seed, id, Stream::Spread, w_.tick, n + 1);
                return std::pair{r * std::cos(turn), r * std::sin(turn)};
            };
            const DVec3 arm = rotate(me.rot1, to_double(gun.pos_m) - me.move->com_m), muzzle = me.move->at1 + arm;
            const DVec3 carried = own_v + cross(me.move->spin, arm);  // a shot keeps the speed of the barrel it leaves
            DVec3 way = normalized(nose * fc->convergence_m - (arm - nose * dot(arm, nose)));
            if (fc->adjust && fc->solved && t->swing_deg > 0) {
                // Shots are spread over the area where the target can be, not put on one point.
                const auto [r, u] = bell(0);
                const double rr = std::sqrt(guess->rr), ru = rr > 1e-9 ? guess->ru / rr : 0, uu = std::sqrt(std::max(0.0, guess->uu - ru * ru));
                const DVec3 aim = guess->at + guess->right * (rr * r) + guess->up * (ru * r + uu * u) - arm - (carried - own_v) * guess->flight_s;
                const DVec3 want = normalized(aim), axis = cross(way, want);
                const double sine = length(axis), off = std::atan2(sine, dot(way, want)), most = t->swing_deg * kRad;
                // A gun can only swing so far. Point too far away and the computer gives up: aiming stays the pilot's job.
                const double turn = off <= most ? off : most * std::max(0.0, 1 - (off - most) / (0.5 * most));
                if (sine > 1e-9) way = rotate(rotation(axis * (turn / sine)), way);
            }
            const auto [x, y] = bell(2);
            const auto [right, up] = sideways(way);
            way = normalized(way + right * (x * t->spread_deg * kRad) + up * (y * t->spread_deg * kRad));
            w_.shots.push_back({id, {me.rig->id}, t->code, 0, u32(std::ceil(1.5 * t->range_m / t->speed_mps / kDt)), muzzle, carried + way * double(t->speed_mps)});
            w_.flashes.push_back({Flash::Muzzle, me.rig->id, to_double(gun.pos_m), {0, 0, -1}, {}, t->width_m * 5, 0, t->colour});
            if (t->shell_kg > 0) {
                RigidBody& b = w_.reg.get<RigidBody>(me.rig->e);
                b.velocity_mps = b.velocity_mps - way * (t->shell_kg * t->speed_mps / me.move->mass_kg);
            }
            gun.wait_s += t->interval_s;
            fc->gap_s += t->interval_s / float(alive);
            ++fc->shots;
        }
    }
}

// ---- turrets

// Turns one turret towards a direction in its own frame, without its barrels touching the hull on the way.
static void turn_turret(Turret& t, const TurretType& type, const TurretKind& k, float want_turn, float want_raise) {
    const float dt = float(kDt), bin = 360.f / kArcSteps;
    auto wrap = [](float a) { a = std::fmod(a + 180, 360.f); return a < 0 ? a + 180 : a - 180; };
    auto open = [&](float at) { return arc_at(type.barrel_free, at) <= k.highest_deg; };
    // The short way round, unless the ship is in it. If it is in both, as far as it goes.
    const float shortest = wrap(want_turn - t.turn_deg);
    auto clear_way = [&](float way) { for (float d = bin; d < std::abs(way) + bin; d += bin) if (!open(t.turn_deg + std::copysign(std::min(d, std::abs(way)), way))) return false; return true; };
    float way = shortest;
    if (!clear_way(shortest)) { const float other = shortest - std::copysign(360.f, shortest); if (clear_way(other)) way = other; }
    // The barrels rise before they come to something high, and the house waits for them if it must.
    const float sign = way < 0 ? -1.f : 1.f, stop = t.turn_dps * t.turn_dps / (2 * k.turn_dps2);
    float need = std::max(k.lowest_deg, arc_at(type.barrel_free, t.turn_deg)), room = std::abs(way);
    for (float d = bin * 0.5f; d <= std::min(std::abs(way), stop + 3 * bin); d += bin * 0.5f) {
        const float there = arc_at(type.barrel_free, t.turn_deg + sign * d);
        if (there <= k.highest_deg) need = std::max(need, there);
        if (there > t.raise_deg + 0.3f) { room = std::min(room, std::max(0.f, d - bin * 0.5f)); if (there > k.highest_deg) break; }
    }
    auto drive = [&](float& at, float& rate, float left, float most, float accel) {  // full speed, then a stop exactly there
        const float brake = std::min(std::sqrt(2 * accel * std::abs(left)), std::abs(left) / dt), goal = std::clamp(std::copysign(brake, left), -most, most);
        rate += std::clamp(goal - rate, -accel * dt, accel * dt);
        if (std::abs(left) < 0.02f && std::abs(rate) <= accel * dt) rate = left / dt;
        at += rate * dt;
    };
    drive(t.turn_deg, t.turn_dps, sign * room, k.turn_dps, k.turn_dps2);
    t.turn_deg = wrap(t.turn_deg);
    const float goal = std::clamp(std::max(want_raise, need), k.lowest_deg, k.highest_deg);
    drive(t.raise_deg, t.raise_dps, goal - t.raise_deg, k.raise_dps, k.raise_dps * 4);
}

// Every turret of one ship: what it aims at, how it gets there, and whether it fires.
void Battle::run_turrets(const Body& me, FireControl& fc, const Body* target, const Prediction* guess) {
    const WeaponRules& rules = w_.catalog->rules;
    const double tau = rules.aim.manoeuvre_memory_s;
    const DQuat to_ship = conjugate(me.rot1);
    const std::string& side = w_.reg.get<Ship>(me.rig->e).side;
    const Hull* hull = w_.reg.try_get<Hull>(me.rig->e);
    if (hull && hull->destroyed) return;
    for (const auto e : me.rig->turrets) {
        Turret& t = w_.reg.get<Turret>(e);
        if (t.health_frac <= 0 || t.index >= me.type->turrets.size()) continue;
        const TurretType& type = me.type->turrets[t.index];
        const TurretKind& kind = me.type->turret_kinds[type.kind];
        const WeaponType* weapon = kind.weapon.empty() ? nullptr : w_.catalog->weapon(kind.weapon);
        t.wait_s = std::max(float(-kDt), t.wait_s - float(kDt));
        const bool led = fc.looking && weapon && (fc.chosen.empty() || fc.chosen == weapon->id), alone = !led && fc.self_choose && weapon;
        const auto axes = turret_axes(t.up);
        const DVec3 foot = to_double(t.pos_m), high = to_double(axes.up);
        const DVec3 pivot = rotate(me.rot1, foot + high * kind.pivot.y - me.move->com_m), carried = me.move->velocity + cross(me.move->spin, pivot);

        // The spot to hit, from the pivot, once the target and the shot have both travelled.
        DVec3 aim;
        double flight = 0;
        bool have = false, spread = false;
        const Body* at = nullptr;
        if (led) {
            const DVec3 look = to_double(fc.look) - pivot;
            have = true;
            if (target && fc.adjust && guess) {
                const DVec3 v = target->move->velocity + cross(target->move->spin, me.move->at1 + to_double(fc.look) - target->move->at1) - carried;
                std::tie(aim, flight) = meet(look, v, to_double(fc.seen_accel), weapon->speed_mps, tau);
                spread = true;
            } else { aim = look; flight = length(look) / weapon->speed_mps; }
        } else if (alone) {
            auto bearing = [&](DVec3 d) { const DVec3 u = rotate(to_ship, d); return std::pair{float(std::atan2(dot(u, to_double(axes.side)), dot(u, to_double(axes.ahead))) / kRad), float(std::asin(std::clamp(dot(normalized(u), high), -1.0, 1.0)) / kRad)}; };
            const u64 every = std::max<u64>(1, u64(rules.turrets.choose_s / kDt));
            if ((w_.tick + t.index) % every == 0) {
                double best = 1e300;
                t.target = {};
                for (const Body& o : bodies_) {
                    if (o.rig == me.rig || w_.reg.get<Ship>(o.rig->e).side == side || w_.reg.get<Hull>(o.rig->e).destroyed) continue;
                    const DVec3 d = o.move->at1 - me.move->at1 - pivot;
                    const double far = length(d) - o.type->radius_m * 0.5;
                    if (far > weapon->range_m || far >= best) continue;
                    const auto [turn, raise] = bearing(d);
                    if (raise > kind.highest_deg || arc_at(type.shot_free, turn) > raise) continue;
                    best = far;
                    t.target = {o.rig->id};
                }
            }
            if (t.target.id) for (const Body& o : bodies_) if (o.rig->id == t.target.id) { at = &o; break; }
            if (at && !w_.reg.get<Hull>(at->rig->e).destroyed) {
                std::tie(aim, flight) = meet(at->move->at1 - me.move->at1 - pivot, at->move->velocity - carried, {}, weapon->speed_mps, tau);
                have = true;
            } else t.target = {};
        }
        if (!led && !alone) t.target = {};

        float want_turn = t.heading_deg, want_raise = 0, off = 180;
        t.state = have ? TurretState::Turning : alone ? TurretState::NoTarget : TurretState::Rest;
        t.aim_m = have ? float(length(aim)) : 0;
        if (have) {
            const DVec3 d = normalized(rotate(to_ship, aim));
            want_raise = float(std::asin(std::clamp(dot(d, high), -1.0, 1.0)) / kRad);
            want_turn = float(std::atan2(dot(d, to_double(axes.side)), dot(d, to_double(axes.ahead))) / kRad);
            const float free = std::max(kind.lowest_deg, arc_at(type.shot_free, want_turn));
            const bool blocked = free > want_raise + 0.01f || want_raise > kind.highest_deg;
            turn_turret(t, type, kind, want_turn, want_raise);
            const float left = std::remainder(want_turn - t.turn_deg, 360.f) * std::cos(want_raise * float(kRad));
            off = std::hypot(left, want_raise - t.raise_deg);
            const float wide = at ? float(std::atan2(double(at->type->radius_m) * 0.3, double(t.aim_m)) / kRad) : 0;
            if (blocked) t.state = TurretState::HullInTheWay;
            else if (t.aim_m > 1.5f * weapon->range_m) t.state = TurretState::TooFar;
            else if (off <= std::max(rules.turrets.on_target_deg, wide) && arc_at(type.shot_free, t.turn_deg) <= t.raise_deg + 0.3f) t.state = TurretState::OnTarget;
        } else if (t.turn_dps != 0 || t.raise_dps != 0 || std::abs(std::remainder(want_turn - t.turn_deg, 360.f)) > 0.02f || t.raise_deg < arc_at(type.barrel_free, want_turn) - 0.02f)
            turn_turret(t, type, kind, want_turn, want_raise);

        if (t.state != TurretState::OnTarget || t.wait_s > 0 || !(led ? fc.firing : true)) continue;
        // All its barrels at once. Each shot leaves along the barrel as it stands now, a little off for the spread of the gun and,
        // with the computer on, for where the target may have moved to.
        const DQuat house = normalized(to_double(turret_rotation(t.up, t.turn_deg))), tilt = rotation({t.raise_deg * kRad, 0, 0});
        const DVec3 along = rotate(house, rotate(tilt, DVec3{0, 0, -1})), barrel = rotate(me.rot1, along);
        // The table of free directions is made for every 5 degrees. This looks along the barrels themselves, so that nothing thin is missed.
        const double past = 2.2 * me.type->radius_m;
        if (std::ranges::any_of(kind.muzzles, [&](const Vec3& m) { const DVec3 end = foot + rotate(house, to_double(kind.pivot) + rotate(tilt, to_double(m - kind.pivot))) + along * 0.5; return touch(me, end, end + along * past).has_value(); })) {
            t.state = TurretState::HullInTheWay;
            continue;
        }
        for (const Vec3& m : kind.muzzles) {
            if (w_.shots.size() >= kMostShots) break;
            const u64 id = w_.next_shot_++;
            auto bell = [&](u32 n) {
                const double r = std::sqrt(-2 * std::log(1 - random_unit(w_.seed, id, Stream::Spread, w_.tick, n))), turn = 2 * kPi * random_unit(w_.seed, id, Stream::Spread, w_.tick, n + 1);
                return std::pair{r * std::cos(turn), r * std::sin(turn)};
            };
            const DVec3 local = foot + rotate(house, to_double(kind.pivot) + rotate(tilt, to_double(m - kind.pivot))), arm = rotate(me.rot1, local - me.move->com_m);
            DVec3 way = barrel;
            if (spread && guess) {
                const auto [r, u] = bell(0);
                const double rr = std::sqrt(guess->rr), ru = rr > 1e-9 ? guess->ru / rr : 0, uu = std::sqrt(std::max(0.0, guess->uu - ru * ru));
                way = normalized(way * std::max(1.0, length(aim)) + guess->right * (rr * r) + guess->up * (ru * r + uu * u));
            }
            const auto [x, y] = bell(2);
            const auto [right, up] = sideways(way);
            way = normalized(way + right * (x * weapon->spread_deg * kRad) + up * (y * weapon->spread_deg * kRad));
            w_.shots.push_back({id, {me.rig->id}, weapon->code, 0, u32(std::ceil(1.5 * weapon->range_m / weapon->speed_mps / kDt)), me.move->at1 + arm, me.move->velocity + cross(me.move->spin, arm) + way * double(weapon->speed_mps)});
            w_.flashes.push_back({Flash::Muzzle, me.rig->id, local, to_float(rotate(to_ship, barrel)), {}, weapon->width_m * 5, 0, weapon->colour});
            if (weapon->shell_kg > 0) {
                RigidBody& b = w_.reg.get<RigidBody>(me.rig->e);
                b.velocity_mps = b.velocity_mps - way * (weapon->shell_kg * weapon->speed_mps / me.move->mass_kg);
            }
            ++fc.shots;
        }
        t.wait_s += weapon->interval_s;
    }
}

}  // namespace ssg
