#include "sim/world.h"

namespace ssg {
namespace {

constexpr double kDt = kTickSeconds, kPi = 3.14159265358979323846, kRad = kPi / 180;
constexpr u32 kMostShots = 32768, kOwnerSafeTicks = 6, kLookTicks = 12, kMostPatches = 60000, kHealTicks = 6;
constexpr i32 kMostRings = 24;

DVec3 flat(DVec3 v, DVec3 along) { return v - along * dot(v, along); }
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
        const double r = dot(v, p.right) * k.area, u = dot(v, p.up) * k.area;
        p.rr += r * r;
        p.ru += r * u;
        p.uu += u * u;
    };
    auto add_round = [&](double s) { s *= k.area; p.rr += s * s; p.uu += s * s; };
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

    const double gun = range * weapon.spread_deg * kRad * k.spread, mount = range * k.aim_error_mrad * 1e-3 * k.spread;
    const double rr = p.rr + gun * gun + mount * mount, uu = p.uu + gun * gun + mount * mount;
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
        if (w_.in_hangar(m.e)) continue;
        by_id_.emplace(m.id, u32(bodies_.size()));
        bodies_.push_back({&rigs[i], &m, &type->second, m.at0 - rotate(rot0, m.com_m), t.pos_m, rot0, rot1, w_.hull_state(m.e, type->second)});
    }

    if (!w_.shots.empty()) {
        // Missiles in flight can be hit too, by anyone but their own side. Sorted from left to right, so that a shot looks only at those near it.
        struct Mark { DVec3 at, v; double size; u32 index, side; };
        std::vector<Mark> marks;
        std::vector<std::string_view> sides;
        auto side_index = [&](std::string_view s) { const auto it = std::ranges::find(sides, s); if (it != sides.end()) return u32(it - sides.begin()); sides.push_back(s); return u32(sides.size() - 1); };
        std::vector<u32> side_of;
        if (!w_.missiles.empty()) {
            for (const Body& b : bodies_) side_of.push_back(side_index(w_.reg.get<Ship>(b.rig->e).side));
            for (u32 i = 0; i < w_.missiles.size(); ++i) if (const WeaponType* t = w_.catalog->weapon(w_.missiles[i].weapon); t && t->flight) marks.push_back({w_.missiles[i].pos_m, w_.missiles[i].velocity_mps, t->flight->size_m, i, side_index(w_.missiles[i].side)});
            std::ranges::sort(marks, [](const Mark& a, const Mark& b) { return std::pair(a.at.x, a.index) < std::pair(b.at.x, b.index); });
        }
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
                if (!marks.empty()) {
                    const auto from_ship = by_id_.find(s.owner.id);
                    const u32 mine = from_ship == by_id_.end() ? ~0u : side_of[from_ship->second];
                    const double near = length(s.velocity_mps) * kDt + weapon->proximity_m + 60;
                    for (auto m = std::ranges::lower_bound(marks, s.pos_m.x - near, {}, [](const Mark& k) { return k.at.x; }); m != marks.end() && m->at.x <= s.pos_m.x + near; ++m) {
                        if (m->side == mine) continue;
                        const DVec3 from = s.pos_m - m->at, path = (s.velocity_mps - m->v) * kDt;
                        const double r = m->size + weapon->proximity_m, long2 = std::max(1e-12, dot(path, path)), half = dot(from, path), c = dot(from, from) - r * r, inner = half * half - long2 * c;
                        const double when = c <= 0 ? 0 : inner > 0 ? (-half - std::sqrt(inner)) / long2 : 2;
                        if (when >= 0 && when <= 1 && when < best.touch.when) { best = {i, 0, {when, {}, 0}, m->at + (m->v * kDt) * when + from + path * when, normalized(path), weapon->proximity_m > 0}; best.missile = i32(m->index); }
                    }
                }
                if (best.touch.when <= 1) out.push_back(best);
            }
        });
        std::vector<u8> gone(w_.shots.size());
        std::vector<Strike> in_time = strikes;
        std::ranges::stable_sort(in_time, [](const Strike& a, const Strike& b) { return a.touch.when < b.touch.when; });
        for (const Strike& s : in_time) {
            if (s.missile >= 0) {
                Missile& m = w_.missiles[size_t(s.missile)];
                if (m.hp <= 0) continue;  // another shot was quicker
                Shot& shot = w_.shots[s.shot];
                const WeaponType& t = *w_.catalog->weapon(shot.weapon);
                gone[s.shot] = 1;
                if (FireControl* f = w_.find_part<FireControl>(shot.owner.id)) ++f->hits;
                if (s.early || t.fragments) burst(nullptr, s.at, shot.velocity_mps, t, shot, 1);
                else m.hp -= t.pierce + t.blast + t.heat;
                if (m.hp <= 0) w_.emit("missile.shot_down", m.owner.id, {{"weapon", w_.catalog->weapon(m.weapon)->id}, {"by", w_.path_of(shot.owner.id)}});
                continue;
            }
            gone[s.shot] = 1;
            strike(s, gone);
        }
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
    run_missiles();
    recover();
    shoot();
    break_up();
}

// The first thing the path meets: a turret that still stands, or the hull.
std::optional<Battle::Touch> Battle::touch(const Body& body, DVec3 from, DVec3 to) const {
    std::optional<Touch> best;
    if (const auto hull = body.type->first(from, to, body.now)) best = Touch{hull->when, hull->normal, hull->zone};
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

// What the class of the shooter makes of the class of its target: how much more harm it does, and how much gets past armour.
std::pair<float, float> Battle::between(u64 shooter, const Body& target) const {
    const Ship* s = shooter ? w_.get<Ship>(shooter) : nullptr;
    const auto type = s ? w_.catalog->ships.find(s->type) : w_.catalog->ships.end();
    const ShipClass* c = type == w_.catalog->ships.end() ? nullptr : w_.catalog->rules.ship_class(type->second.ship_class);
    if (!c) return {1.f, 0.f};
    const auto harm = c->harm.find(target.type->ship_class), through = c->through.find(target.type->ship_class);
    return {harm == c->harm.end() ? 1.f : harm->second, through == c->through.end() ? 0.f : through->second};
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

    const auto [harm, through] = between(s.owner.id, body);
    const Blow blow{t.type, t.pierce * scale, t.blast * scale, t.heat * scale, t.penetration_mm * scale, t.depth_m, t.blast_radius_m, t.fuse_depth_m, w_.catalog->rules.types[size_t(t.type)].shield * t.shield, w_.catalog->rules.types[size_t(t.type)].rip * t.rip, t.colour, harm, through, t.layers};
    if (hurt(body, hit.at, hit.along, hit.touch, blow, s.owner.id) == Outcome::Glanced) {
        const DVec3 n = rotate(body.rot1, to_double(hit.touch.normal)), surface = body.move->velocity, v = s.velocity_mps - surface;
        s.velocity_mps = surface + (v - n * (2 * dot(v, n))) * 0.5;
        s.pos_m = place + n * 0.05;
        s.owner = {};  // it can hit anyone now
        gone[hit.shot] = 2;
    }
}

// Which side of the shield covers a place: an index into Shield::kEnergy.
static u32 facing_at(const Shield& s, const ShipType& type, DVec3 at);
u32 Battle::facing_of(const Body& body, const Shield& s, DVec3 at) const { return facing_at(s, *body.type, at); }

// ---- the net: a honeycomb of patches over the hull. Only worn and broken ones are kept.

namespace {
constexpr const char* kSides[6]{"fore", "aft", "port", "starboard", "dorsal", "ventral"};
constexpr float kHexagon = 0.8660254f;  // area of one that is 1 wide
}  // namespace

NetCell* Battle::patch(u64 ship, i32 side, i32 q, i32 r, i32 layer) { return const_cast<NetCell*>(w_.patch(ship, side, q, r, layer)); }

// The patch, stored from now on. Nothing where there is no hull under it: the net ends there. Other pointers into the net are void afterwards.
NetCell* Battle::patch_or_new(const Body& body, i32 side, i32 q, i32 r, i32 layer, float cell_m, Vec3 near) {
    if (NetCell* c = patch(body.rig->id, side, q, r, layer)) return c;
    if (w_.net.size() >= kMostPatches) return nullptr;
    const NetFrame& f = net_frame(side);
    const float deep = std::max(cell_m * 3, body.type->radius_m * 0.035f);
    const Vec3 middle = net_middle(side, q, r, cell_m) + f.out * dot(near, f.out), reach = f.out * deep;
    const auto hull = body.type->first(to_double(middle + reach), to_double(middle - reach), body.now);
    if (!hull) return nullptr;
    w_.net.push_back({{body.rig->id}, side, q, r, layer, middle + reach * float(1 - 2 * hull->when), hull->normal, 1, true, 0});
    w_.net_table_.add(w_.net, u32(w_.net.size() - 1));
    return &w_.net.back();
}

// From which side the net is laid where a shot lands. Close to patches that are worn already it is theirs, so that small gear on
// the hull does not split a hole; elsewhere the hull around the spot decides.
i32 Battle::net_side(const Body& body, i32 layers, DVec3 at, DVec3 along, Vec3 normal, float cell_m) {
    const Vec3 spot = to_float(at);
    i32 best = -1;
    float nearest = 1.6f * cell_m;
    for (i32 side = 0; side < 6; ++side) {
        const auto [q, r] = net_index(side, spot, cell_m);
        for (i32 layer = 0; layer < layers; ++layer) for (i32 i = -1; i < 6; ++i)
            if (const NetCell* c = patch(body.rig->id, side, q + (i < 0 ? 0 : kNetWays[i][0]), r + (i < 0 ? 0 : kNetWays[i][1]), layer))
                if (const float d = length(c->at - spot); d < nearest) { nearest = d; best = side; }
    }
    if (best >= 0) return best;
    const DVec3 across = normalized(cross(along, std::abs(along.y) < 0.9 ? DVec3{0, 1, 0} : DVec3{1, 0, 0})), up = cross(across, along);
    Vec3 sum = normal;
    for (const auto& [x, y] : {std::pair{1.0, 0.0}, {-1.0, 0.0}, {0.0, 1.0}, {0.0, -1.0}}) {
        const DVec3 a = at + (across * x + up * y) * double(cell_m);
        if (const auto hull = body.type->first(a - along * (2.0 * cell_m), a + along * (2.0 * cell_m), body.now)) sum = sum + hull->normal;
    }
    float most = -1e9f;
    for (i32 side = 0; side < 6; ++side) if (const float d = dot(sum, net_frame(side).out); d > most) { most = d; best = side; }
    return best;
}

// A shield is a net. Its sides have their energy, and every patch holds only what is left of it: a worn patch breaks sooner, and what it
// cannot hold goes on to the patches round it, as far as those are there. Where they are not, it flies on: to the next layer, if the ship
// has several, and in the end to the armour. A shot breaks one layer at most, unless its weapon is made to go through more.
// Returns the share of the hit that gets through.
float Battle::through_shield(const Body& body, DVec3 at, DVec3 along, Vec3 normal, const Blow& blow, float amount) {
    Shield* s = w_.reg.try_get<Shield>(body.rig->e);
    if (!s || s->strength <= 0 || amount <= 0) return 1;
    const u32 facing = facing_of(body, *s, at);
    float& energy = s->*Shield::kEnergy[facing];
    s->*Shield::kQuiet[facing] = 0;
    if (energy <= 0) return 1;
    const auto& net = w_.catalog->rules.net;
    const u64 ship = body.rig->id;
    const float cell = net.cell_size(body.type->radius_m);
    const Vec3 spot = to_float(at);
    const i32 layers = i32(std::max(1u, s->layers)), side = net_side(body, layers, at, along, normal, cell);
    const auto [q0, r0] = net_index(side, spot, cell);

    float flying = 1;  // the share of the shot that is still on its way in
    u32 breaks = std::max(1u, blow.layers);
    for (i32 layer = 0; layer < layers && flying > 1e-4f && energy > 0; ++layer) {
        const float holds = s->per_m2 * s->*Shield::kPower[facing] * kHexagon * cell * cell * (net.weak_hold + (1 - net.weak_hold) * std::min(1.f, energy / s->most(facing)));
        int torn = 0;
        // Wears one patch down and returns what it could not hold. One that has not grown back far enough yet is no patch.
        auto pull = [&](i32 q, i32 r, float load) {
            NetCell* c = load > 0 ? patch_or_new(body, side, q, r, layer, cell, spot) : nullptr;
            if (!c || !c->solid) return load;
            c->quiet_s = 0;
            const float taken = std::min(load, c->whole * holds);
            c->whole -= taken / holds;
            if (c->whole < 0.01f) { c->whole = 0; c->solid = false; ++torn; }
            return load - taken;
        };
        // The patches of a ring that still hold, and how many there are in all where there is hull.
        std::vector<std::pair<i32, i32>> live;
        auto look = [&](i32 ring) {
            live.clear();
            int all = 0;
            i32 q = q0 + kNetWays[4][0] * ring, r = r0 + kNetWays[4][1] * ring;
            for (const auto& way : kNetWays) for (i32 i = 0; i < ring; ++i, q += way[0], r += way[1])
                if (const NetCell* c = patch_or_new(body, side, q, r, layer, cell, spot)) { ++all; if (c->solid) live.emplace_back(q, r); }
            return all ? float(live.size()) / float(all) : -1.f;
        };

        const NetCell* here = patch(ship, side, q0, r0, layer);
        if (here && !here->solid) {  // through a hole. What passes close to the rim catches on it
            for (const auto& way : kNetWays) {
                const Vec3 to = net_middle(side, q0 + way[0], r0 + way[1], cell) - net_middle(side, q0, r0, cell);
                const float border = 0.5f - dot(spot - net_middle(side, q0, r0, cell), to) / (cell * cell);
                pull(q0 + way[0], r0 + way[1], amount * flying * blow.shield * blow.rip * net.edge_rip * std::clamp(1 - border / std::max(0.01f, net.edge_reach), 0.f, 1.f));
            }
            continue;
        }
        const float drain = amount * flying * blow.shield, taken = std::min(energy, drain), load = taken * blow.rip;
        float through = 0;
        if (load > 0) {
            float held = look(1);
            const float share = live.empty() ? 0.f : net.share;
            float rest = pull(q0, r0, load * (1 - share));
            if (held < 0) rest = 0;  // a speck of hull with nothing round it
            for (i32 ring = 1; ring <= kMostRings && (rest > 0.004f * load || ring == 1); ++ring) {  // crumbs are not worth following
                if (ring > 1) held = look(ring);
                if (held < 0) break;  // the net ends here
                through += rest * (1 - held);
                const float each = (rest * held + (ring == 1 ? load * share : 0)) / float(std::max<size_t>(1, live.size()));
                rest = 0;
                for (const auto& [q, r] : live) rest += pull(q, r, each);
            }
            through += rest;
        }
        const float slip = load > 0 ? std::min(1.f, through / load) : 0;
        energy -= taken * (1 - slip);
        if (blow.heat > 0) s->heat = std::min(1.f, s->heat + w_.catalog->rules.heat.shield_heat * blow.heat * flying * (1 - slip) * blow.shield / s->strength);
        if (torn) {  // told once, when a hole opens where there was none
            int open = 0;
            for (i32 q = -6; q <= 6; ++q) for (i32 r = std::max(-6, -q - 6); r <= std::min(6, -q + 6); ++r) if (const NetCell* c = patch(ship, side, q0 + q, r0 + r, layer)) open += !c->solid;
            if (open <= torn) w_.emit("shield.torn", ship, {{"facing", kSides[side]}, {"layer", layer + 1}, {"layers", layers}, {"right_m", std::round(spot.x)}, {"up_m", std::round(spot.y)}, {"fwd_m", std::round(-spot.z)}});
        }
        if (energy <= 0) w_.emit("shield.down", ship, {{"facing", kSides[facing]}});
        const NetCell* hit = patch(ship, side, q0, r0, layer);
        if (breaks > 1 && layer + 1 < layers && hit && !hit->solid) --breaks;  // broken, and the shot goes on to the next one with all it has
        else flying *= drain > 0 ? 1 - taken / drain * (1 - slip) : 1;
    }
    return flying;
}

// Torn cloth grows back from its rim, under fire or not: the more of its neighbours hold, the faster a patch heals. A broken one lets
// shots through until it has grown to `form_at`; so a hole under steady fire is broken open again and again, and never becomes a wall.
void Battle::grow_net() {
    if (w_.net.empty()) return;
    const auto& net = w_.catalog->rules.net;
    constexpr float dt = float(kDt) * kHealTicks;
    std::unordered_map<u64, const Body*> by_id;
    for (const Body& b : bodies_) by_id.emplace(b.rig->id, &b);
    std::array<float, 7> speed;  // by the number of neighbours that hold
    for (int i = 0; i <= 6; ++i) speed[size_t(i)] = std::max(0.01f, std::pow(float(i) / 6, net.heal_join));
    std::vector<std::pair<u32, float>> healed;
    bool gone = false;
    const Body* body = nullptr;
    Shield* s = nullptr;
    u64 last = ~0ull;
    for (u32 i = 0; i < w_.net.size(); ++i) {
        NetCell& c = w_.net[i];
        if (c.ship.id != last) {
            last = c.ship.id;
            const auto o = by_id.find(last);
            body = o == by_id.end() ? nullptr : o->second;
            s = body ? w_.reg.try_get<Shield>(body->rig->e) : nullptr;
        }
        if (!s || s->strength <= 0 || s->mend || c.layer >= i32(s->layers)) { c.whole = 2; gone = true; continue; }
        if ((w_.tick + last) % kHealTicks) continue;
        c.quiet_s += dt;
        const u32 facing = facing_of(*body, *s, to_double(c.at));
        float& energy = s->*Shield::kEnergy[facing];
        if (energy <= 0) continue;
        size_t held = 0;
        for (const auto& way : kNetWays) { const NetCell* n = patch(last, c.side, c.q + way[0], c.r + way[1], c.layer); held += !n || n->solid; }
        const float grown = std::min(1 - c.whole, net.heal_per_s * speed[held] * (1 - 0.7f * s->heat) * std::sqrt(std::min(1.f, energy / s->most(facing))) * dt), cell = net.cell_size(body->type->radius_m);
        healed.emplace_back(i, grown);
        energy = std::max(0.f, energy - grown * s->per_m2 * s->*Shield::kPower[facing] * kHexagon * cell * cell * net.heal_cost);
    }
    for (const auto& [i, grown] : healed) {  // all at once, so that their order does not matter
        NetCell& c = w_.net[i];
        c.whole += grown;
        if (c.whole >= net.form_at) c.solid = true;
        gone |= c.whole >= 0.9999f;
    }
    if (!gone) return;
    std::erase_if(w_.net, [](const NetCell& c) { return c.whole >= 0.9999f; });
    w_.net_table_.rebuild(w_.net);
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
        const auto [harm, through] = between(shot.owner.id, o);
        if (t.blast > 0) {
            double nearest = 1e30;
            for (const auto z : o.rig->zones) { const Zone& one = w_.reg.get<Zone>(z); nearest = std::min(nearest, distance_to_box(to_float(local), one.low, one.high)); }
            if (nearest < t.blast_radius_m && length(local) > 0) {
                const DVec3 inwards = local * (-1 / length(local));
                const auto wall = touch(o, local, local + inwards * (o.type->radius_m + t.blast_radius_m));
                const DVec3 where = wall ? local + inwards * (wall->when * (o.type->radius_m + t.blast_radius_m)) : local;
                hurt(o, where, inwards, wall ? *wall : Touch{0, to_float(inwards * -1.0), 0}, {t.type, 0, t.blast * scale * float(1 - nearest / t.blast_radius_m), 0, t.penetration_mm, 0, t.blast_radius_m, 0, shield, rip, t.colour, harm, through, t.layers}, shot.owner.id);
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
                hurt(o, local + way * (wall->when * reach), way, *wall, {DamageType::Flak, t.fragment_damage * scale, 0, 0, t.fragment_mm, 1, 0, 0, shield, rip, t.colour, harm, through}, shot.owner.id);
        }
    }
    // Missiles are too small to follow every fragment to: they take as many as pass through their size on average.
    const Ship* from = shot.owner.id ? w_.get<Ship>(shot.owner.id) : nullptr;
    for (Missile& m : w_.missiles) {
        const DVec3 to = m.pos_m - at;
        const double d = length(to);
        if (m.hp <= 0 || (from && m.side == from->side) || d > std::max(double(t.blast_radius_m), t.proximity_m * 3.0)) continue;
        const WeaponType* kind = w_.catalog->weapon(m.weapon);
        if (!kind || !kind->flight) continue;
        float harm = t.blast * float(std::max(0.0, 1 - d / std::max(0.01f, t.blast_radius_m)));
        if (t.fragments && (d < 1 || dot(to, ahead) > d * std::cos(t.cone_deg * kRad))) { const double wide = std::max(1.0, d * std::tan(t.cone_deg * kRad)); harm += t.fragment_damage * float(t.fragments * std::min(1.0, kind->flight->size_m * kind->flight->size_m / (wide * wide))); }
        m.hp -= harm * scale;
        if (m.hp <= 0) w_.emit("missile.shot_down", m.owner.id, {{"weapon", kind->id}, {"by", w_.path_of(shot.owner.id)}});
    }
}

void Battle::recover() {
    const auto& heat = w_.catalog->rules.heat;
    grow_net();
    for (const Body& o : bodies_) {
        if (!o.rig->modules.empty()) run_modules(o);
        if (Hull* h = w_.reg.try_get<Hull>(o.rig->e); h && h->mend) { std::erase_if(w_.scars, [&](const Scar& c) { return c.ship.id == o.rig->id; }); h->mend = false; }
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
        std::vector<u32> low;  // only sides that have been left alone for a while
        for (u32 i = 0; i < std::min(6u, s->facings); ++i) {
            float& quiet = s->*Shield::kQuiet[i];
            quiet = std::min(1e3f, quiet + float(kDt));
            float& energy = s->*Shield::kEnergy[i];
            energy = std::min(energy, s->most(i));  // a lost projector takes its share with it
            if (quiet >= s->delay_s && energy < s->most(i)) low.push_back(i);
        }
        if (hull && hull->destroyed) continue;
        for (const u32 i : low) { float& energy = s->*Shield::kEnergy[i]; energy = std::min(s->most(i), energy + s->recharge_per_s * s->*Shield::kPower[i] * (hull ? hull->power : 1.f) * (1 - s->heat) * float(kDt) / float(low.size())); }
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
    seen_by_.clear();  // whom each side sees, by place in bodies_
    for (const std::string_view side : sides) seen_by_.try_emplace(std::string(side), std::vector<u8>(bodies_.size()));
    for (const Contact& c : w_.contacts) if (c.now >= Sight::Track) if (const auto it = by_id.find(c.ship.id); it != by_id.end()) if (const auto by = seen_by_.find(c.side); by != seen_by_.end()) by->second[it->second] = 1;
    for (u32 mine = 0; mine < bodies_.size(); ++mine) {
        const Body& me = bodies_[mine];
        const std::vector<u8>& known = seen_by_.find(sides[seen[mine].side])->second;
        FireControl* fc = w_.reg.try_get<FireControl>(me.rig->e);
        if (!fc) continue;
        const bool armed = me.rig->guns.empty() && !me.rig->turrets.empty() && me.type->armed();
        if (me.rig->guns.empty() && !armed && me.rig->launchers.empty()) continue;
        const Hull& whole = w_.reg.get<Hull>(me.rig->e);
        const WeaponType* weapon = nullptr;
        size_t alive = 0;
        for (const auto g : me.rig->guns) {
            Gun& gun = w_.reg.get<Gun>(g);
            gun.wait_s = std::max(float(-kDt), gun.wait_s - float(kDt) * whole.power);  // a little below zero, so that no time is lost between shots
            if (gun.health_frac > 0) { ++alive; if (!weapon) weapon = w_.catalog->weapon(gun.weapon); }
        }
        if (armed) {  // the longest gun that is chosen and still stands does the reckoning
            fc->ranged = 0;
            for (const auto e : me.rig->turrets) {
                const Turret& t = w_.reg.get<Turret>(e);
                const WeaponType* one = t.health_frac > 0 && t.index < me.type->turrets.size() ? w_.catalog->weapon(me.type->turret_kinds[me.type->turrets[t.index].kind].weapon) : nullptr;
                if (one && (fc->chosen.empty() || fc->chosen == one->id)) { ++alive; fc->ranged += t.ranged; if (!weapon || one->range_m > weapon->range_m) weapon = one; }
            }
            fc->ranged /= float(std::max<size_t>(1, alive));
        }
        if (!weapon) for (const auto e : me.rig->launchers) if (const Launcher& tube = w_.reg.get<Launcher>(e); tube.health_frac > 0) { weapon = w_.catalog->weapon(tube.weapon); ++alive; break; }  // nothing but torpedoes
        if (!weapon || !alive) { fc->solved = false; fc->target = {}; fc->locked = false; if (armed) run_turrets(me, *fc, nullptr, nullptr); continue; }

        const Body* pointed = armed && fc->looking && fc->look_on.id ? body_of(fc->look_on.id) : nullptr;  // whose hull the reticle is on
        if (pointed) fc->look = to_float(pointed->at1 + rotate(pointed->rot1, to_double(fc->look_spot)) - me.at1);
        const DVec3 looked = looked_at(me, *fc);
        const DVec3 nose = armed && fc->looking && length(fc->look) > 1 ? normalized(looked) : rotate(me.rot1, DVec3{0, 0, -1}), own_v = me.move->velocity;
        // The target: whoever of another side is closest to the line of fire. The one we have is kept a little longer.
        // Each ship looks round five times a second, not all in the same tick; in between it only follows the target it has.
        const Body* target = nullptr;
        double best = a.find_deg * kRad;
        const double range = weapon->range_m * a.range_factor;
        auto consider = [&](u32 i, bool held) {
            const Seen& o = seen[i];
            if (o.side == seen[mine].side || o.dead || !known[i]) return;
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
        if (!fc->locked && pointed && !w_.reg.get<Hull>(pointed->rig->e).destroyed && w_.reg.get<Ship>(pointed->rig->e).side != w_.reg.get<Ship>(me.rig->e).side) target = pointed;  // however far its middle is from the reticle
        else if (!fc->locked && (w_.tick + me.rig->id) % kLookTicks == 0)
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
            if (target == pointed) { spot = me.move->at1 + looked - target->move->at1; spot_found = true; }
            else if (armed && fc->looking) {  // the pilot points at a place where the target is now; the lead comes on top
                const DVec3 from = rotate(conjugate(target->rot1), me.move->at1 - target->at1), ray = rotate(conjugate(target->rot1), nose * (length(target->move->at1 - me.move->at1) + t.radius_m));
                if (const auto hull = touch(*target, from, from + ray)) { spot = target->at1 + rotate(target->rot1, from + ray * hull->when) - target->move->at1; spot_found = true; }
            } else if (t.radius_m > 60) {
                const double far = length(target->move->at1 - me.move->at1) + t.radius_m, time = far / weapon->speed_mps;
                const DVec3 from = rotate(conjugate(target->rot1), me.move->at1 - target->at1), ray = rotate(conjugate(target->rot1), nose * far - (v - own_v) * time);
                if (const auto hull = touch(*target, from, from + ray)) spot = target->at1 + rotate(target->rot1, from + ray * hull->when) - target->move->at1;
            }
            guess = predict({target->move->at1 + spot - me.move->at1, v - own_v, to_double(fc->seen_accel), reach, target->rot1, {t.width_m, t.height_m, t.length_m}, length(me.move->spin), fc->track_s, armed ? 1 - (1 - weapon->tighten_to) * fc->ranged : me.type->ship_class == "starfighter" ? a.fixed_area : a.fixed_area_large, armed ? rules.turrets.aim_error_mrad : 0.0, armed ? 1 - (1 - weapon->tighten_to) * fc->ranged : 1.0}, *weapon, rules);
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
            if (whole.blind) { fc->solved = false; fc->chance = 0; guess.reset(); }  // nobody left to reckon
        }

        if (!me.rig->launchers.empty()) launch(me, *fc, target);
        if (armed) { run_turrets(me, *fc, target, guess ? &*guess : nullptr); continue; }
        fc->gap_s = std::max(float(-kDt), fc->gap_s - float(kDt) * whole.power);
        if (!fc->firing) continue;
        for (size_t tries = 0; tries < me.rig->guns.size() && fc->gap_s <= 0; ++tries) {  // the barrels take turns
            const entt::entity e = me.rig->guns[fc->next_gun++ % me.rig->guns.size()];
            Gun& gun = w_.reg.get<Gun>(e);
            const WeaponType* t = w_.catalog->weapon(gun.weapon);
            if (!t || gun.health_frac <= 0 || gun.wait_s > 0 || w_.shots.size() >= kMostShots) continue;
            if (fc->rounds_max) {
                if (!fc->rounds) break;  // no gas or shells left
                if (--fc->rounds == 0) w_.emit("weapon.empty", me.rig->id, {{"weapon", t->id}});
            }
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
            w_.flashes.push_back({Flash::Muzzle, me.rig->id, to_double(gun.pos_m), {0, 0, -1}, {}, t->width_m * 5, 0, t->colour, t->code});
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

// Someone of our own side stands between a gun and what it shoots at.
bool Battle::friend_in_line(const Body& me, DVec3 from, DVec3 way, double reach) const {
    const std::string& side = w_.reg.get<Ship>(me.rig->e).side;
    for (const Body& o : bodies_) {
        if (o.rig == me.rig) continue;
        const DVec3 d = o.move->at1 - from;
        const double along = dot(d, way), wide = o.type->radius_m * 0.8 + along * 0.004;
        if (along < 0 || along - o.type->radius_m > reach || dot(d, d) - along * along > wide * wide) continue;
        if (w_.reg.get<Ship>(o.rig->e).side == side && !w_.reg.get<Hull>(o.rig->e).destroyed) return true;
    }
    return false;
}

// How far the barrels must turn and rise to point along d, which is in system axes.
static std::pair<float, float> bearing_of(const TurretAxes& axes, DQuat to_ship, DVec3 d) {
    const DVec3 u = rotate(to_ship, d);
    return {float(std::atan2(dot(u, to_double(axes.side)), dot(u, to_double(axes.ahead))) / kRad), float(std::asin(std::clamp(dot(normalized(u), to_double(axes.up)), -1.0, 1.0)) / kRad)};
}

static u32 facing_at(const Shield& s, const ShipType& type, DVec3 at) {  // which side of the shield covers a place: an index into Shield::kEnergy
    const double x = at.x / type.width_m, y = at.y / type.height_m, z = at.z / type.length_m;
    if (s.facings == 2) return z >= 0;
    if (s.facings < 6) return 0;
    if (std::abs(z) >= std::max(std::abs(x), std::abs(y))) return z >= 0;
    return std::abs(x) >= std::abs(y) ? (x > 0 ? 3 : 2) : y > 0 ? 4 : 5;
}

float shield_wear(const World& w, u64 ship, entt::entity e, const ShipType& type, Vec3 at, Vec3 normal) {
    const Shield* s = w.reg.try_get<Shield>(e);
    if (!s || s->strength <= 0) return 0;
    const u32 facing = facing_at(*s, type, to_double(at));
    const float energy = std::clamp(s->*Shield::kEnergy[facing] / std::max(1e-6f, s->most(facing)), 0.f, 1.f), cell = w.catalog->rules.net.cell_size(type.radius_m);
    if (energy <= 0) return 1;
    const i32 layers = i32(std::max(1u, s->layers));
    float most = 0;
    if (!w.net.empty()) for (i32 side = 0; side < 6; ++side) {
        if (dot(normal, net_frame(side).out) < 0.5f) continue;
        const auto [q0, r0] = net_index(side, at, cell);
        float worn = 0;
        for (i32 layer = 0; layer < layers; ++layer)
            for (i32 q = -3; q <= 3; ++q) for (i32 r = std::max(-3, -q - 3); r <= std::min(3, -q + 3); ++r)
                if (const NetCell* c = w.patch(ship, side, q0 + q, r0 + r, layer)) worn += c->solid ? 1 - c->whole : 1;
        most = std::max(most, worn / float(37 * layers));
    }
    return 1 - (1 - most) * (0.4f + 0.6f * energy);
}

std::vector<Section> sections_seen(const World& w, const Rig& rig, const ShipType& type, const HullState& now, DVec3 eye) {
    const auto& rules = w.catalog->rules.turrets;
    std::vector<Section> out;
    for (const ZoneBox& z : type.zones) {
        const DVec3 middle = to_double((z.low + z.high) * 0.5f), way = normalized(middle - eye), end = middle + way * double(length(z.high - z.low) * 0.5f);
        const auto hull = type.first(eye, end, now);
        if (!hull || hull->zone >= type.zones.size()) continue;
        const float open = -dot(hull->normal, to_float(way));
        if (open < 0.1f) continue;
        const Zone* zone = nullptr;
        for (const auto e : rig.zones) if (w.reg.get<Name>(e).id == type.zones[hull->zone].id) { zone = &w.reg.get<Zone>(e); break; }
        if (!zone) continue;
        const Vec3 spot = to_float(eye + (end - eye) * hull->when);
        const float left = zone->structure / std::max(1e-6f, zone->structure_max);
        float worth = (0.5f + 0.5f * open) * (left > 0 ? 1 + rules.section_hurt * (1 - left) : rules.section_gutted) * (1 + rules.section_worn * shield_wear(w, rig.id, rig.e, type, spot, hull->normal));
        // A small one is easy to miss from far away, so gunners rather take one that looks large.
        const Vec3 size = type.zones[hull->zone].high - type.zones[hull->zone].low, from{std::abs(float(way.x)), std::abs(float(way.y)), std::abs(float(way.z))};
        const float looks = std::sqrt(from.x * size.y * size.z + from.y * size.x * size.z + from.z * size.x * size.y) / std::max(1e-3f, rules.section_large * type.radius_m);
        worth *= 1 - rules.section_size * (1 - std::clamp(looks, 0.f, 1.f));
        for (const ModuleType& m : type.modules) if (m.zone == hull->zone) { worth *= 1.2f; break; }  // something worth hitting behind it
        out.push_back({hull->zone, spot, hull->normal, worth});
    }
    return out;
}

std::optional<Section> pick_section(const World& w, const Rig& rig, const ShipType& type, const HullState& now, DVec3 eye, u64 who, u32 run, float dice) {
    std::optional<Section> best;
    for (Section s : sections_seen(w, rig, type, now, eye)) {
        s.worth *= 1 - dice * float(random_unit(w.seed, who, Stream::AiChoice, run, 100 + s.zone));
        if (!best || s.worth > best->worth) best = s;
    }
    return best;
}

// Turrets of one battery agree on one section of a great ship. They like one whose shield is worn or whose hull is hurt, join other
// batteries of their ship on it until enough are there, and stay with it unless another is much better.
void Battle::aim_battery(const Body& me, const Body& at, std::vector<entt::entity> guns) {
    const auto& rules = w_.catalog->rules.turrets;
    const DQuat to_ship = conjugate(me.rot1), to_target = conjugate(at.rot1);
    for (int round = 0; round < 2 && !guns.empty(); ++round) {  // the second one is for those that cannot reach what the others took
        const u32 battery = me.type->turrets[w_.reg.get<Turret>(guns[0]).index].battery;
        DVec3 from;
        for (const auto e : guns) from = from + to_double(w_.reg.get<Turret>(e).pos_m) * (1.0 / double(guns.size()));
        from = me.at1 + rotate(me.rot1, from);
        auto can_reach = [&](entt::entity e, Vec3 spot) {
            const Turret& t = w_.reg.get<Turret>(e);
            const TurretType& type = me.type->turrets[t.index];
            const auto [turn, raise] = bearing_of(turret_axes(t.up), to_ship, at.at1 + rotate(at.rot1, to_double(spot)) - (me.at1 + rotate(me.rot1, to_double(t.pos_m))));
            return raise <= me.type->turret_kinds[type.kind].highest_deg && arc_at(type.shot_free, turn) <= raise;
        };
        // Who of the ship's other batteries is on which section already.
        std::array<std::vector<u32>, ZoneSet::kMost> on;
        std::vector<u32> firing;
        std::array<u32, ZoneSet::kMost> mine{};
        for (const auto e : me.rig->turrets) {
            const Turret& t = w_.reg.get<Turret>(e);
            if (t.health_frac <= 0 || t.target.id != at.rig->id || t.section < 0 || t.section >= i32(ZoneSet::kMost)) continue;
            const u32 b = me.type->turrets[t.index].battery;
            if (b == battery) { mine[size_t(t.section)] += std::ranges::find(guns, e) != guns.end(); continue; }
            if (std::ranges::find(on[size_t(t.section)], b) == on[size_t(t.section)].end()) on[size_t(t.section)].push_back(b);
            if (std::ranges::find(firing, b) == firing.end()) firing.push_back(b);
        }
        const size_t enough = std::max<size_t>(1, size_t(std::ceil(rules.section_share * float(firing.size() + 1))));

        const DVec3 eye = rotate(to_target, from - at.at1);
        struct Choice { Vec3 spot; float worth = -1; };
        std::array<Choice, ZoneSet::kMost> all;
        std::vector<const Body*> pieces;  // broken off and adrift: they stop shots meant for the ship behind them
        for (const Body& o : bodies_) if (w_.reg.get<Hull>(o.rig->e).from.id && dot(o.at1 - from, at.at1 - from) > 0 && length(o.at1 - from) < length(at.at1 - from) + at.type->radius_m) pieces.push_back(&o);
        for (const Section& seen : sections_seen(w_, *at.rig, *at.type, at.now, eye)) {  // what can be seen of the hull from here
            if (seen.zone >= ZoneSet::kMost) continue;
            const Vec3 spot = seen.spot;
            float worth = seen.worth;
            const DVec3 place = at.at1 + rotate(at.rot1, to_double(spot));
            if (std::ranges::any_of(pieces, [&](const Body* o) { return touch(*o, rotate(conjugate(o->rot1), from - o->at1), rotate(conjugate(o->rot1), place - o->at1)).has_value(); })) worth *= 0.15f;
            const size_t others = on[seen.zone].size();
            const bool there = mine[seen.zone] * 2 >= guns.size();  // who is there already does not leave because others came
            worth *= others < enough || there ? 1 + rules.section_join * float(std::min<size_t>(others, 3)) : 0.3f;
            worth *= 0.8f + 0.4f * float(random_unit(w_.seed, me.rig->id * 1000 + battery, Stream::AiChoice, at.rig->id, seen.zone));
            if (there) worth *= rules.section_keep;
            if (worth <= all[seen.zone].worth) continue;
            size_t reach = 0;
            for (const auto e : guns) reach += can_reach(e, spot);
            worth *= float(reach) / float(guns.size());
            if (worth > all[seen.zone].worth) all[seen.zone] = {spot, worth};
        }
        const auto best = std::ranges::max_element(all, {}, &Choice::worth);
        if (best->worth <= 0) return;
        const i32 section = i32(best - all.begin());
        // Those that are at it keep their spot as long as it can be seen, so that all goes into one place.
        Vec3 spot = best->spot;
        for (const auto e : guns)
            if (const Turret& t = w_.reg.get<Turret>(e); t.section == section) {
                const DVec3 old = to_double(t.spot);
                const auto wall = at.type->first(eye, old + normalized(old - eye) * 5.0, at.now);
                if (wall && wall->zone == u32(section) && length(eye + (old + normalized(old - eye) * 5.0 - eye) * wall->when - old) < 0.05 * at.type->radius_m) { spot = t.spot; break; }
            }
        std::vector<entt::entity> rest;
        for (const auto e : guns) {
            if (!can_reach(e, spot)) { rest.push_back(e); continue; }
            Turret& t = w_.reg.get<Turret>(e);
            if (t.section >= 0 && length(t.spot - spot) > 1) t.ranged *= rules.range_shift_keep;
            t.section = section;
            t.spot = spot;
        }
        guns = std::move(rest);
    }
}

// Every turret of one ship: what it aims at, how it gets there, and whether it fires.
void Battle::run_turrets(const Body& me, FireControl& fc, const Body* target, const Prediction* guess) {
    const WeaponRules& rules = w_.catalog->rules;
    const double tau = rules.aim.manoeuvre_memory_s;
    const DQuat to_ship = conjugate(me.rot1);
    const std::string& side = w_.reg.get<Ship>(me.rig->e).side;
    const Hull* hull = w_.reg.try_get<Hull>(me.rig->e);
    if (hull && hull->destroyed) return;
    const std::vector<u8>& known = seen_by_.find(side)->second;
    const Pilot* pilot = w_.reg.try_get<Pilot>(me.rig->e);
    const bool only_answers = pilot && !pilot->manned && (pilot->stance == Stance::Neutral || pilot->stance == Stance::Passive || pilot->fire == FireRule::Answer), spares = pilot && !pilot->manned && pilot->fire == FireRule::Hold;  // shoots only at those who shot first
    const u64 every = std::max<u64>(1, u64(rules.turrets.choose_s / kDt)), often = std::max<u64>(1, u64(rules.turrets.section_s / std::max(0.01f, rules.turrets.choose_s)));
    const float crowd = std::max(0.1f, rules.missiles.crowd);
    // The hull under the reticle is what the pilot shoots at, whichever target is locked.
    const Body* pointed = fc.looking && fc.look_on.id ? body_of(fc.look_on.id) : nullptr;
    const Body* goal = pointed ? pointed : target;
    const DVec3 looked = looked_at(me, fc);
    std::map<u64, u32> on_ship, on_missile;  // how many turrets are at each small target already, so that not all go for one
    if (fc.self_choose != SelfChoose::Off) for (const auto e : me.rig->turrets) { const Turret& t = w_.reg.get<Turret>(e); if (t.health_frac <= 0) continue; if (t.missile) ++on_missile[t.missile]; else if (t.target.id) ++on_ship[t.target.id]; }
    std::map<std::pair<u32, u64>, std::vector<entt::entity>> agree;  // by battery and target: who has to agree on a section now
    for (const auto e : me.rig->turrets) {
        Turret& t = w_.reg.get<Turret>(e);
        if (t.health_frac <= 0 || t.index >= me.type->turrets.size()) continue;
        const TurretType& type = me.type->turrets[t.index];
        const TurretKind& kind = me.type->turret_kinds[type.kind];
        const WeaponType* weapon = kind.weapon.empty() ? nullptr : w_.catalog->weapon(kind.weapon);
        t.wait_s = std::max(float(-kDt), t.wait_s - float(kDt) * (hull ? hull->power : 1.f));
        bool led = fc.looking && weapon && (fc.chosen.empty() || fc.chosen == weapon->id) && fc.self_choose != SelfChoose::All;
        const auto axes = turret_axes(t.up);
        const float spread_now = kind.spread_at(t.missile ? std::max(t.ranged, 0.7f) : t.ranged);  // of gun and mount: it narrows as the range is found. A missile comes straight at us, which makes it easy
        const double tilt_error = rules.turrets.aim_error_mrad * 1e-3 * spread_now;
        const DVec3 foot = to_double(t.pos_m), high = to_double(axes.up);
        const DVec3 pivot = rotate(me.rot1, foot + high * kind.pivot.y - me.move->com_m), carried = me.move->velocity + cross(me.move->spin, pivot);

        // The spot to hit, from the pivot, once the target and the shot have both travelled.
        DVec3 aim;
        double flight = 0;
        bool have = false, spread = false;
        const Body* at = nullptr;
        const Missile* shot_at = nullptr;
        auto bearing = [&](DVec3 d) { return bearing_of(axes, to_ship, d); };
        if (led) {
            const DVec3 look = looked - pivot;
            have = true;
            if (goal && fc.adjust && (guess || goal != target)) {
                const DVec3 v = goal->move->velocity + cross(goal->move->spin, me.move->at1 + looked - goal->move->at1) - carried;
                std::tie(aim, flight) = meet(look, v, goal == target ? to_double(fc.seen_accel) : DVec3{}, weapon->speed_mps, tau);
                spread = goal == target;
            } else { aim = look; flight = length(look) / weapon->speed_mps; }
            if (fc.self_choose == SelfChoose::Idle) {  // no use to the pilot from where it stands: it looks after itself
                const auto [turn, raise] = bearing(aim);
                if (raise > kind.highest_deg || arc_at(type.shot_free, turn) > raise + 0.01f || length(aim) > 1.2 * weapon->range_m) { led = have = spread = false; aim = {}; flight = 0; }
            }
        }
        const bool alone = !led && fc.self_choose != SelfChoose::Off && weapon;
        if (alone) {
            const bool now = (w_.tick + type.battery) % every == 0;  // a battery looks round together
            if (now) {
                double best = 1e300;
                const u64 before = t.target.id;
                if (t.missile) --on_missile[t.missile]; else if (before) --on_ship[before];
                t.target = {};
                t.missile = 0;
                if (!spares) for (const Body& o : bodies_) {
                    if (o.rig == me.rig || w_.reg.get<Hull>(o.rig->e).destroyed) continue;
                    if (const std::string& other = w_.reg.get<Ship>(o.rig->e).side; other == side || (only_answers && (pilot->angry_s <= 0 || other != pilot->angry_at))) continue;
                    const DVec3 d = o.move->at1 - me.move->at1 - pivot;
                    const double gap = length(d) - o.type->radius_m * 0.5;
                    if (gap > weapon->range_m || !known[size_t(&o - bodies_.data())]) continue;
                    // The nearest one, but a gun does not waste itself on something it will hardly ever hit. The pilot's locked target comes first.
                    const double wide = std::max(1.0, gap) * (weapon->spread_deg * kRad + tilt_error), chance = std::min(1.0, o.type->radius_m * o.type->radius_m * 0.25 / (wide * wide));
                    // Light guns look for fighters and missiles first, heavy ones for great ships: see "roles" in data/weapons.json.
                    const double likes = kind.likes[std::min<size_t>(o.type->class_index, kind.likes.size() - 1)];
                    if (likes <= 0) continue;
                    double far = std::max(1.0, gap) / ((0.12 + chance) * likes) * (fc.locked && fc.target.id == o.rig->id ? 0.1 : 1);
                    if (o.type->radius_m < 60) if (const auto n = on_ship.find(o.rig->id); n != on_ship.end()) far *= 1 + n->second / crowd;
                    if (far >= best) continue;
                    const auto [turn, raise] = bearing(d);
                    if (raise > kind.highest_deg || arc_at(type.shot_free, turn) > raise) continue;
                    best = far;
                    t.target = {o.rig->id};
                }
                if (kind.likes_missiles > 0) for (const Missile& m : w_.missiles) {
                    if (m.side == side || m.hp <= 0 || (only_answers && m.target.id != me.rig->id)) continue;
                    const WeaponType* what = w_.catalog->weapon(m.weapon);
                    const DVec3 d = m.pos_m - me.move->at1 - pivot;
                    const double gap = length(d);
                    if (!what || !what->flight || gap > weapon->range_m || dot(m.velocity_mps - me.move->velocity, d) > 0) continue;  // past us already
                    const double wide = std::max(1.0, gap) * (weapon->spread_deg * kRad + tilt_error), size = what->flight->size_m + 0.5 * weapon->proximity_m, chance = std::min(1.0, size * size / (wide * wide));
                    const auto n = on_missile.find(m.id);
                    const double far = std::max(1.0, gap) / ((0.12 + chance) * kind.likes_missiles) * (m.target.id == me.rig->id ? 1 : 2.5) * (n == on_missile.end() ? 1.0 : 1 + n->second / std::max(2.0, what->flight->hp / 60.0));
                    if (far >= best) continue;
                    const auto [turn, raise] = bearing(d);
                    if (raise > kind.highest_deg || arc_at(type.shot_free, turn) > raise) continue;
                    best = far;
                    t.target = {};
                    t.missile = m.id;
                }
                if (t.missile) ++on_missile[t.missile]; else if (t.target.id) ++on_ship[t.target.id];
                if (t.target.id != before) t.section = -1;
            }
            shot_at = t.missile ? w_.missile(t.missile) : nullptr;
            if (!shot_at || shot_at->hp <= 0) { t.missile = 0; shot_at = nullptr; }
            if (t.target.id) at = body_of(t.target.id);
            if (at && !w_.reg.get<Hull>(at->rig->e).destroyed) {
                DVec3 spot;  // on a great ship the battery picks a section of the hull
                if (at->type->radius_m > 60) {
                    if (t.section >= 0 && at->now.gone.has(u32(t.section))) t.section = -1;
                    if (now && (t.section < 0 || (w_.tick + type.battery) / every % often == 0)) agree[{type.battery, t.target.id}].push_back(e);
                    if (t.section >= 0) spot = at->at1 + rotate(at->rot1, to_double(t.spot)) - at->move->at1;
                }
                std::tie(aim, flight) = meet(at->move->at1 + spot - me.move->at1 - pivot, at->move->velocity + cross(at->move->spin, spot) - carried, {}, weapon->speed_mps, tau);
                have = true;
            } else t.target = {};
            if (shot_at) { std::tie(aim, flight) = meet(shot_at->pos_m - me.move->at1 - pivot, shot_at->velocity_mps - carried, {}, weapon->speed_mps, tau); have = true; }
        }
        if (!alone) { t.target = {}; t.missile = 0; t.section = -1; }

        // Finding the range: every salvo at the same target puts the next one closer. A target that weaves, or a turn of the own ship, spoils it.
        const Body* fired_on = led ? goal : at;
        if (!shot_at && (fired_on ? fired_on->rig->id : 0) != t.ranged_on.id) {
            if (fired_on) t.ranged = 0;
            if (fired_on || t.ranged <= 0) t.ranged_on = {fired_on ? fired_on->rig->id : 0};
        }
        if (t.ranged > 0 && !shot_at) {
            double loss = length(me.move->spin) * rules.turrets.range_turn;
            if (!fired_on || t.state != TurretState::OnTarget) loss += 1 / std::max(0.1, double(rules.turrets.range_forget_s));
            if (fired_on) loss += rules.turrets.range_dodge * std::min(1.0, length(cross(fired_on->move->spin, fired_on->move->velocity)) * flight * flight / std::max(1.0, double(fired_on->type->radius_m)));
            t.ranged = std::max(0.f, t.ranged - float(loss * kDt));
        }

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
            // On a small target it is enough to point somewhere at it; on a great one it is the section that counts.
            const float wide = shot_at ? 0.5f : at && t.section < 0 ? float(std::atan2(double(at->type->radius_m) * 0.3, double(t.aim_m)) / kRad) : 0;
            if (blocked) t.state = TurretState::HullInTheWay;
            else if (t.aim_m > 1.5f * weapon->range_m) t.state = TurretState::TooFar;
            else if (off <= std::max(rules.turrets.on_target_deg * spread_now, wide) && arc_at(type.shot_free, t.turn_deg) <= t.raise_deg + 0.3f) t.state = TurretState::OnTarget;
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
        if (alone && friend_in_line(me, me.move->at1 + pivot, barrel, t.aim_m)) continue;
        // The whole salvo is a little off together, since the mount never points exactly; each shot scatters on top of that.
        const auto [aside, aloft] = sideways(barrel);
        auto error = [&](u32 n) { return tilt_error * std::sqrt(-2 * std::log(1 - random_unit(w_.seed, w_.next_shot_, Stream::Spread, w_.tick, 4))) * (n ? std::sin(2 * kPi * random_unit(w_.seed, w_.next_shot_, Stream::Spread, w_.tick, 5)) : std::cos(2 * kPi * random_unit(w_.seed, w_.next_shot_, Stream::Spread, w_.tick, 5))); };
        const DVec3 off_mark = aside * error(0) + aloft * error(1);
        for (const Vec3& m : kind.muzzles) {
            if (w_.shots.size() >= kMostShots) break;
            const u64 id = w_.next_shot_++;
            auto bell = [&](u32 n) {
                const double r = std::sqrt(-2 * std::log(1 - random_unit(w_.seed, id, Stream::Spread, w_.tick, n))), turn = 2 * kPi * random_unit(w_.seed, id, Stream::Spread, w_.tick, n + 1);
                return std::pair{r * std::cos(turn), r * std::sin(turn)};
            };
            const DVec3 local = foot + rotate(house, to_double(kind.pivot) + rotate(tilt, to_double(m - kind.pivot))), arm = rotate(me.rot1, local - me.move->com_m);
            DVec3 way = normalized(barrel + off_mark);
            if (spread && guess) {
                const auto [r, u] = bell(0);
                const double rr = std::sqrt(guess->rr), ru = rr > 1e-9 ? guess->ru / rr : 0, uu = std::sqrt(std::max(0.0, guess->uu - ru * ru));
                way = normalized(way * std::max(1.0, length(aim)) + guess->right * (rr * r) + guess->up * (ru * r + uu * u));
            }
            const auto [x, y] = bell(2);
            const auto [right, up] = sideways(way);
            way = normalized(way + right * (x * weapon->spread_deg * spread_now * kRad) + up * (y * weapon->spread_deg * spread_now * kRad));
            if (const DVec3 from = local + along * 0.5; touch(me, from, from + rotate(to_ship, way) * past)) way = barrel;  // its scatter would graze the own hull; along the barrel is clear
            w_.shots.push_back({id, {me.rig->id}, weapon->code, 0, u32(std::ceil(1.5 * weapon->range_m / weapon->speed_mps / kDt)), me.move->at1 + arm, me.move->velocity + cross(me.move->spin, arm) + way * double(weapon->speed_mps)});
            w_.flashes.push_back({Flash::Muzzle, me.rig->id, local, to_float(rotate(to_ship, barrel)), {}, weapon->width_m * 5, 0, weapon->colour, weapon->code});
            if (weapon->shell_kg > 0) {
                RigidBody& b = w_.reg.get<RigidBody>(me.rig->e);
                b.velocity_mps = b.velocity_mps - way * (weapon->shell_kg * weapon->speed_mps / me.move->mass_kg);
            }
            ++fc.shots;
        }
        t.wait_s += weapon->interval_s;
        if (fired_on) t.ranged += (1 - t.ranged) * (1 - std::exp(-weapon->interval_s / std::max(0.1f, kind.tighten_s)));  // each kind of gun at its own pace
    }
    for (auto& [who, guns] : agree) if (const Body* o = body_of(who.second)) aim_battery(me, *o, std::move(guns));
}

}  // namespace ssg
