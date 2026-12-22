#include "sim/world.h"

namespace ssg {
namespace {

constexpr double kDt = kTickSeconds, kPi = 3.14159265358979323846, kRad = kPi / 180;
constexpr u32 kMostShots = 32768, kOwnerSafeTicks = 6, kLookTicks = 12;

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

Prediction predict(const Track& k, const WeaponType& weapon, const WeaponRules& rules) {
    const auto& a = rules.aim;
    const double tau = a.manoeuvre_memory_s;
    // How far an acceleration carries a ship in t seconds, if pilots keep one up for about tau seconds. Starts as t*t/2.
    auto carried = [tau](double t) { return tau * tau * (std::exp(-t / tau) - 1 + t / tau); };

    Prediction p;
    double t = length(k.to_target) / weapon.speed_mps;
    for (int i = 0; i < 8; ++i) {  // the shot also takes time to reach the place the target has moved to
        p.at = k.to_target + k.velocity * t + k.accel * carried(t);
        t = length(p.at) / weapon.speed_mps;
        if (t > 60) break;
    }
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
        const DQuat turn = normalized(to_double(turret_rotation(t.up, turret_turn(t, double(w_.tick) * kDt)))), back = conjugate(turn);
        const auto hit = kind.shape.first(rotate(back, from - to_double(t.pos_m)), rotate(back, to - to_double(t.pos_m)));
        if (hit && (!best || hit->when < best->when)) best = Touch{hit->when, to_float(rotate(turn, to_double(hit->normal))), type.zone, e};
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

    const Blow blow{t.type, t.pierce * scale, t.blast * scale, t.heat * scale, t.penetration_mm * scale, t.depth_m, t.blast_radius_m, t.fuse_depth_m, w_.catalog->rules.types[size_t(t.type)].shield, t.colour};
    if (hurt(body, hit.at, hit.along, hit.touch, blow, s.owner.id) == Outcome::Glanced) {
        const DVec3 n = rotate(body.rot1, to_double(hit.touch.normal)), surface = body.move->velocity, v = s.velocity_mps - surface;
        s.velocity_mps = surface + (v - n * (2 * dot(v, n))) * 0.5;
        s.pos_m = place + n * 0.05;
        s.owner = {};  // it can hit anyone now
        gone[hit.shot] = 2;
    }
}

float Battle::through_shield(const Body& body, DVec3 at, const Blow& blow, float amount) {
    Shield* s = w_.reg.try_get<Shield>(body.rig->e);
    if (!s || s->strength <= 0 || amount <= 0) return 1;
    float Shield::*side = &Shield::fore;
    const double x = at.x / body.type->width_m, y = at.y / body.type->height_m, z = at.z / body.type->length_m;
    if (s->facings == 2) side = z < 0 ? &Shield::fore : &Shield::aft;
    else if (s->facings >= 6) {
        if (std::abs(z) >= std::max(std::abs(x), std::abs(y))) side = z < 0 ? &Shield::fore : &Shield::aft;
        else if (std::abs(x) >= std::abs(y)) side = x > 0 ? &Shield::starboard : &Shield::port;
        else side = y > 0 ? &Shield::dorsal : &Shield::ventral;
    }
    float& energy = s->*side;
    s->quiet_s = 0;
    if (energy <= 0) return 1;
    const float bleed = std::max(0.f, 0.5f * (1 - energy / (0.25f * s->strength)));  // a failing facing leaks
    const float drain = amount * (1 - bleed) * blow.shield, taken = std::min(energy, drain);
    energy -= taken;
    if (blow.heat > 0) s->heat = std::min(1.f, s->heat + w_.catalog->rules.heat.shield_heat * blow.heat * blow.shield / s->strength);
    if (energy <= 0) w_.emit("shield.down", body.rig->id, {{"facing", side == &Shield::fore ? "fore" : side == &Shield::aft ? "aft" : side == &Shield::port ? "port" : side == &Shield::starboard ? "starboard" : side == &Shield::dorsal ? "dorsal" : "ventral"}});
    return bleed + (1 - bleed) * (1 - taken / drain);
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
    const float turn = turret_turn(t, double(w_.tick) * kDt);
    t.health_frac = std::max(0.f, t.health_frac - amount / std::max(0.1f, t.hp_max));
    if (t.health_frac > 0) return;
    t.stopped_deg = turn;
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
        for (const auto p : body.rig->turrets) {
            Turret& t = w_.reg.get<Turret>(p);
            if (t.health_frac > 0) t.stopped_deg = turret_turn(t, double(w_.tick) * kDt);
            t.health_frac = 0;
        }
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
    const float share = through_shield(body, at, b, whole);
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
    const float shield = w_.catalog->rules.types[size_t(t.type)].shield;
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
                hurt(o, where, inwards, wall ? *wall : Touch{0, to_float(inwards * -1.0), 0}, {t.type, 0, t.blast * scale * float(1 - nearest / t.blast_radius_m), 0, t.penetration_mm, 0, t.blast_radius_m, 0, shield, t.colour}, shot.owner.id);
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
                hurt(o, local + way * (wall->when * reach), way, *wall, {DamageType::Flak, t.fragment_damage * scale, 0, 0, t.fragment_mm, 1, 0, 0, shield, t.colour}, shot.owner.id);
        }
    }
}

void Battle::recover() {
    const auto& heat = w_.catalog->rules.heat;
    for (const Body& o : bodies_) {
        for (const auto e : o.rig->zones) {
            Zone& z = w_.reg.get<Zone>(e);
            if (z.temperature_k <= 300) continue;
            const float hot = z.temperature_k - 300, time = heat.cool_s * std::sqrt(std::max(1.f, z.armour_max_mm / 5));  // thick plates cool slowly
            z.temperature_k = hot < 1 ? 300 : 300 + hot * std::exp(float(-kDt) / time);
        }
        Shield* s = w_.reg.try_get<Shield>(o.rig->e);
        if (!s) continue;
        s->quiet_s = std::min(1e3f, s->quiet_s + float(kDt));
        s->heat = std::max(0.f, s->heat - float(kDt) / heat.shield_cool_s);
        const Hull* hull = w_.reg.try_get<Hull>(o.rig->e);
        if (s->quiet_s < s->delay_s || (hull && hull->destroyed)) continue;
        std::vector<float*> low;
        const std::array<float*, 6> all{&s->fore, &s->aft, &s->port, &s->starboard, &s->dorsal, &s->ventral};
        for (u32 i = 0; i < std::min(6u, s->facings); ++i) if (*all[i] < s->strength) low.push_back(all[i]);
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
        if (!fc || me.rig->guns.empty()) continue;
        const WeaponType* weapon = nullptr;
        size_t alive = 0;
        for (const auto g : me.rig->guns) {
            Gun& gun = w_.reg.get<Gun>(g);
            gun.wait_s = std::max(float(-kDt), gun.wait_s - float(kDt));  // a little below zero, so that no time is lost between shots
            if (gun.health_frac > 0) { ++alive; if (!weapon) weapon = w_.catalog->weapon(gun.weapon); }
        }
        if (!weapon || !alive) { fc->solved = false; fc->target = {}; continue; }

        const DVec3 nose = rotate(me.rot1, DVec3{0, 0, -1}), own_v = me.move->velocity;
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
        if (held != by_id.end()) consider(held->second, true);
        if ((w_.tick + me.rig->id) % kLookTicks == 0)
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
            if (t.radius_m > 60) {
                const double far = length(target->move->at1 - me.move->at1) + t.radius_m, time = far / weapon->speed_mps;
                const DVec3 from = rotate(conjugate(target->rot1), me.move->at1 - target->at1), ray = rotate(conjugate(target->rot1), nose * far - (v - own_v) * time);
                if (const auto hull = touch(*target, from, from + ray)) spot = target->at1 + rotate(target->rot1, from + ray * hull->when) - target->move->at1;
            }
            guess = predict({target->move->at1 + spot - me.move->at1, v - own_v, to_double(fc->seen_accel), reach, target->rot1, {t.width_m, t.height_m, t.length_m}, length(me.move->spin), fc->track_s}, *weapon, rules);
            fc->solved = guess->flight_s * weapon->speed_mps <= 1.5 * weapon->range_m;
            fc->lead = to_float(guess->at);
            fc->flight_s = float(guess->flight_s);
            // Only worth something if the nose is close enough for the guns to swing onto it.
            const double off = std::atan2(length(cross(nose, guess->at)), dot(nose, guess->at)), most = std::max(1e-6, weapon->swing_deg * kRad);
            fc->in_reach = off <= most;
            fc->chance = fc->solved ? float(guess->chance * std::clamp(1 - (off - most) / (0.5 * most), 0.0, 1.0)) : 0;
            fc->area_rr = float(guess->rr);
            fc->area_ru = float(guess->ru);
            fc->area_uu = float(guess->uu);
        }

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

}  // namespace ssg
