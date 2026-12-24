// What hits do to a ship: armour, structure, the machines inside, marks on the hull, and pieces that break off.
#include "sim/world.h"

namespace ssg {

constexpr double kDt = kTickSeconds, kPi = 3.14159265358979323846;
constexpr size_t kMostScars = 8000;

double distance_to_box(Vec3 p, Vec3 low, Vec3 high) {
    const double x = std::max({double(low.x - p.x), 0.0, double(p.x - high.x)}), y = std::max({double(low.y - p.y), 0.0, double(p.y - high.y)}), z = std::max({double(low.z - p.z), 0.0, double(p.z - high.z)});
    return std::sqrt(x * x + y * y + z * z);
}
// How much of a line from p along unit d, up to `length`, lies inside a box.
static double inside_box(DVec3 p, DVec3 d, double length, Vec3 low, Vec3 high) {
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
    else if (Launcher* tube = w_.reg.try_get<Launcher>(part)) tube->health_frac = std::max(0.f, tube->health_frac - amount / std::max(0.1f, tube->hp_max));
}

// Where an engine, a gun or a launch tube sits.
Vec3 Battle::place_of(entt::entity part) const {
    if (const Engine* e = w_.reg.try_get<Engine>(part)) return e->pos_m;
    if (const Gun* g = w_.reg.try_get<Gun>(part)) return g->pos_m;
    return w_.reg.get<Launcher>(part).pos_m;
}

// Whatever still works inside a zone, or in the whole ship, stops working.
void Battle::silence(const Body& body, const std::function<bool(entt::entity)>& in) {
    for (const auto* list : {&body.rig->engines, &body.rig->guns, &body.rig->launchers})
        for (const auto p : *list) if (in(zone_at(body, place_of(p)))) hurt_part(body, p, 1e9f);
    for (const auto p : body.rig->turrets) {
        const Turret& t = w_.reg.get<Turret>(p);
        if (t.index < body.type->turrets.size() && in(zone_of(body, body.type->turrets[t.index].zone))) hurt_turret(body, p, 1e9f);
    }
    for (const auto p : body.rig->modules) {
        const Module& one = w_.reg.get<Module>(p);
        if (one.index < body.type->modules.size() && in(zone_of(body, body.type->modules[one.index].zone))) hurt_module(body, p, 1e9f);
    }
}

void Battle::hurt_module(const Body& body, entt::entity module, float amount) {
    Module& m = w_.reg.get<Module>(module);
    if (m.health_frac <= 0 || amount <= 0) return;
    m.health_frac = std::max(0.f, m.health_frac - amount / std::max(0.1f, m.hp_max));
    if (m.health_frac > 0) return;
    if (m.index < body.type->modules.size() && body.type->modules[m.index].explodes > 0 && !w_.reg.get<Hull>(body.rig->e).destroyed) m.fuse_s = w_.catalog->rules.hull.fuse_s;
    w_.emit("module.destroyed", body.rig->id, {{"module", w_.reg.get<Name>(module).id}, {"name", m.index < body.type->modules.size() ? body.type->modules[m.index].name : ""}, {"explodes", m.fuse_s > 0}});
}

// What the machines inside give the ship, and those that are about to blow up.
void Battle::run_modules(const Body& body) {
    Hull& hull = w_.reg.get<Hull>(body.rig->e);
    if (hull.destroyed) return;
    const auto& rules = w_.catalog->rules.hull;
    float reactors = 0, running = 0, boost[6]{};
    int bridges = 0, manned = 0;
    std::vector<entt::entity> burst;
    for (const auto e : body.rig->modules) {
        Module& m = w_.reg.get<Module>(e);
        if (m.index >= body.type->modules.size()) continue;
        const ModuleType& t = body.type->modules[m.index];
        if (m.kind == ModuleKind::Reactor) { reactors += m.hp_max; running += m.hp_max * m.health_frac; }
        if (m.kind == ModuleKind::Bridge) { ++bridges; manned += m.health_frac > 0; }
        if (m.kind == ModuleKind::ShieldProjector) for (u32 i = 0; i < 6; ++i) if (t.covers >> i & 1) boost[i] += t.boost * m.health_frac;
        if (m.fuse_s >= 0 && (m.fuse_s -= float(kDt)) < 0) burst.push_back(e);
    }
    hull.power = reactors > 0 ? rules.power_floor + (1 - rules.power_floor) * running / reactors : 1;
    hull.blind = bridges > 0 && !manned;
    if (Shield* s = w_.reg.try_get<Shield>(body.rig->e)) for (u32 i = 0; i < 6; ++i) s->*Shield::kPower[i] = body.type->side_power[i] * (body.type->shield.*Shield::kPower[i] + boost[i]);
    for (const auto e : burst) {  // an explosion from inside: no armour in the way
        const ModuleType& t = body.type->modules[w_.reg.get<Module>(e).index];
        w_.emit("module.exploded", body.rig->id, {{"module", t.id}, {"name", t.name}});
        w_.flashes.push_back({Flash::Burst, body.rig->id, to_double(t.pos_m), {0, 1, 0}, {}, t.blast_radius_m * 0.7f, 3, 0xffd0a0});
        const entt::entity home = zone_of(body, t.zone);  // the block it stands in is gone; the rest reaches those round it
        const float power = t.explodes * hull.structure_max, first = home == entt::null ? 0.f : std::min(power, w_.reg.get<Zone>(home).structure);
        wound(body, home, first);
        blast_inside(body, to_double(t.pos_m), power - first, t.blast_radius_m, 6);
    }
}

// Shares an explosion among everything within reach. focus: the higher, the more the nearest zones take.
void Battle::blast_inside(const Body& body, DVec3 centre, float power, float radius, float focus) {
    std::vector<std::pair<entt::entity, float>> near;
    float sum = 0;
    for (const auto e : body.rig->zones) {
        const Zone& one = w_.reg.get<Zone>(e);
        const float close = 1 - float(distance_to_box(to_float(centre), one.low, one.high)) / radius;
        if (close > 0) { near.emplace_back(e, std::pow(close, focus)); sum += near.back().second; }
    }
    for (const auto& [e, close] : near) wound(body, e, power * close / sum);
    auto reach = [&](Vec3 at) { return power * 0.5f * (1 - float(length(to_double(at) - centre)) / radius); };
    for (const auto* list : {&body.rig->engines, &body.rig->guns, &body.rig->launchers}) for (const auto p : *list) hurt_part(body, p, reach(place_of(p)));
    for (const auto p : body.rig->turrets) hurt_turret(body, p, reach(w_.reg.get<Turret>(p).pos_m));
    for (const auto p : body.rig->modules) hurt_module(body, p, reach(w_.reg.get<Module>(p).pos_m));
}

// Leaves a mark on the hull. One that lands in an old one makes that larger.
void Battle::mark(u64 ship, u32 zone, u32 kind, Vec3 at, Vec3 normal, float size, float depth, float heat) {
    const auto begin = std::ranges::lower_bound(w_.scars, ship, {}, [](const Scar& s) { return s.ship.id; });
    const auto end = std::ranges::upper_bound(begin, w_.scars.end(), ship, {}, [](const Scar& s) { return s.ship.id; });
    Scar* old = nullptr;
    auto smallest = end;
    float nearest = 1e30f;
    for (auto s = begin; s != end; ++s) {
        if (smallest == end || s->size_m < smallest->size_m) smallest = s;
        if (const float d = length(s->at - at); s->kind == kind && d < 0.45f * s->size_m && d < nearest) { nearest = d; old = &*s; }
    }
    if (old) {
        const float age = float(double(w_.tick - old->tick) * kDt);
        old->size_m = std::min(std::cbrt(old->size_m * old->size_m * old->size_m + size * size * size), std::max(old->size_m, size * 4));
        old->depth = std::max(old->depth, depth);
        old->heat = std::min(3.f, old->heat * std::exp(-age / 5) + heat);
        old->tick = w_.tick;
        return;
    }
    const Scar made{{ship}, zone, kind, at, normal, size, depth, std::min(3.f, heat), w_.tick};
    if (float(end - begin) < w_.catalog->rules.hull.most_marks && w_.scars.size() < kMostScars) w_.scars.insert(end, made);
    else if (smallest != end && smallest->size_m < size) *smallest = made;
}

void Battle::wound(const Body& body, entt::entity zone, float amount) {
    if (zone == entt::null || amount <= 0) return;
    Zone& z = w_.reg.get<Zone>(zone);
    if (z.hold <= 0) return;
    Hull& hull = w_.reg.get<Hull>(body.rig->e);
    const auto& rules = w_.catalog->rules.hull;
    const float lost = std::min(z.structure, amount), over = amount - lost;
    z.structure -= lost;
    hull.structure = std::max(0.f, hull.structure - lost);
    const auto mine = [&](entt::entity e) { return e == zone; };
    if (lost > 0)
        for (const auto p : body.rig->modules) {  // machines suffer with the hull round them
            const Module& m = w_.reg.get<Module>(p);
            if (m.index < body.type->modules.size() && zone_of(body, body.type->modules[m.index].zone) == zone) hurt_module(body, p, rules.module_share * m.hp_max * lost / std::max(1e-6f, z.structure_max));
        }
    if (lost > 0 && z.structure <= 0) {  // gutted: nothing inside it works any more, and it bursts open
        w_.emit("zone.gutted", body.rig->id, {{"zone", w_.reg.get<Name>(zone).id}});
        silence(body, mine);
        u32 index = 0;
        while (index < body.type->zones.size() && zone_of(body, index) != zone) ++index;
        const Vec3 size = z.high - z.low, middle = (z.high + z.low) * 0.5f;
        const float mean = std::cbrt(size.x * size.y * size.z);
        const u64 dice = body.rig->id * 101 + index;
        // Holes all round it, wherever its own plates are the outer skin; if it has none, in the plates over it.
        const double turn = 2 * kPi * random_unit(w_.seed, dice, Stream::Spread, w_.tick, 0);
        std::vector<Vec3> holes;
        for (const bool any : {false, true}) {
            if (any && !holes.empty()) break;
            for (u32 i = 0; i < 26 && holes.size() < 6; ++i) {
                const u32 k = (i * 11) % 26;  // evenly over a ball, far apart from one to the next
                const double u = 1 - 2 * (k + 0.5) / 26, a = turn + k * 2.39996323, r = std::sqrt(1 - u * u);
                const DVec3 out = DVec3{r * std::cos(a) * size.x, u * size.y, r * std::sin(a) * size.z} * 1.2;
                const auto skin = body.type->first(to_double(middle) + out, to_double(middle), body.now);
                if (!skin || (skin->zone != index && !any)) continue;
                const Vec3 at = to_float(to_double(middle) + out * (1 - skin->when));
                const float wide = mean * (0.5f - 0.05f * float(holes.size()));
                if (std::ranges::any_of(holes, [&](Vec3 h) { return length(h - at) < wide * 0.9f; })) continue;
                holes.push_back(at);
                mark(body.rig->id, skin->zone, Scar::kBreach, body.type->when_shut(skin->zone, at, body.now), skin->normal, wide, 1, 3);
                w_.flashes.push_back({Flash::Burst, body.rig->id, to_double(at), skin->normal, {}, mean * 0.35f, 2, 0xffa050});
            }
        }
    }
    if (over > 0 && z.structure <= 0) {  // what a gutted zone takes goes into what still holds it
        z.hold = std::max(0.f, z.hold - over / std::max(1e-6f, rules.joint_share * z.structure_max));
        if (z.hold <= 0) hull.loose = true;
    }
    if (hull.structure <= 0 && !hull.destroyed) lose(body);
}

// The ship is lost. What is badly worn comes off as it breaks.
void Battle::lose(const Body& body) {
    Hull& hull = w_.reg.get<Hull>(body.rig->e);
    hull.destroyed = hull.loose = true;
    hull.structure = 0;
    for (const auto e : body.rig->modules) { Module& m = w_.reg.get<Module>(e); m.health_frac = 0; m.fuse_s = -1; }
    for (const auto p : body.rig->engines) w_.reg.get<Engine>(p).health_frac = 0;
    for (const auto p : body.rig->guns) w_.reg.get<Gun>(p).health_frac = 0;
    for (const auto p : body.rig->launchers) w_.reg.get<Launcher>(p).health_frac = 0;
    for (const auto p : body.rig->turrets) { Turret& t = w_.reg.get<Turret>(p); t.health_frac = t.turn_dps = t.raise_dps = 0; }
    Zone* weakest = nullptr;
    for (const auto e : body.rig->zones) {
        Zone& z = w_.reg.get<Zone>(e);
        if (z.hold <= 0) continue;
        if (z.structure < w_.catalog->rules.hull.loose_below * z.structure_max) { z.structure = z.hold = 0; weakest = nullptr; continue; }
        if (!weakest || z.structure / z.structure_max < weakest->structure / weakest->structure_max) weakest = &z;
    }
    if (weakest) weakest->structure = weakest->hold = 0;
    w_.emit("ship.destroyed", body.rig->id);
    w_.flashes.push_back({Flash::Lost, body.rig->id, {}, {}, {}, body.type->radius_m, 1, 0xffa050});
}

// Zones that have come loose, and whatever they alone tied to the rest, drift away as bodies of their own. Momentum is kept.
void Battle::break_up() {
    std::vector<const Body*> loose;
    size_t wrecks = 0;
    for (const Body& b : bodies_) { const Hull* h = w_.reg.try_get<Hull>(b.rig->e); if (!h) continue; wrecks += h->from.id != 0; if (h->loose) loose.push_back(&b); }
    const auto& rules = w_.catalog->rules.hull;
    std::vector<u64> dust;
    for (const Body* o : loose) {
        if (const Hull& rest = w_.reg.get<Hull>(o->rig->e); rest.from.id) {
            if (rest.structure > 0) continue;
            const Mass* mass = w_.reg.try_get<Mass>(o->rig->e);
            const DVec3 middle = o->at1 + rotate(o->rot1, mass ? to_double(mass->com_m) : DVec3{});
            w_.flashes.push_back({Flash::Burst, 0, middle, {0, 1, 0}, to_float(o->move->velocity), std::cbrt(rest.structure_max / std::max(1.f, o->type->hull_structure)) * o->type->radius_m * 0.6f, 2, 0xffa050});
            w_.emit("wreck.shattered", o->rig->id);
            dust.push_back(o->rig->id);
            continue;
        }
        const ShipType& type = *o->type;
        const u64 ship = o->rig->id;
        const u32 n = u32(type.zones.size());
        std::vector<entt::entity> zone(n);
        for (u32 i = 0; i < n; ++i) zone[i] = zone_of(*o, i);
        Hull hull = w_.reg.get<Hull>(o->rig->e);
        const ZoneSet lost = hull.lost();
        hull.loose = false;
        std::vector<u32> group(n);
        for (u32 i = 0; i < n; ++i) group[i] = i;
        auto root = [&](u32 i) { while (group[i] != i) i = group[i]; return i; };
        auto there = [&](u32 i) { return !lost.has(i) && zone[i] != entt::null; };
        auto firm = [&](u32 i) { return there(i) && w_.reg.get<Zone>(zone[i]).hold > 0; };
        for (const Joint& j : type.joints) if (firm(j.a) && firm(j.b)) { const u32 a = root(j.a), b = root(j.b); group[std::max(a, b)] = std::min(a, b); }
        struct Piece { ZoneSet zones; double weight{}; };
        std::map<u32, Piece> pieces;
        for (u32 i = 0; i < n; ++i) if (there(i)) { Piece& p = pieces[root(i)]; p.zones.add(i); p.weight += type.zones[i].structure + (firm(i) ? 1e9 : 0); }
        if (pieces.size() < 2) { w_.reg.get<Hull>(o->rig->e) = hull; continue; }
        const u32 main = std::ranges::max_element(pieces, [](const auto& a, const auto& b) { return a.second.weight < b.second.weight; })->first;  // the largest keeps the name and the crew

        ZoneSet off;
        for (const auto& [at, p] : pieces) if (at != main) off = off | p.zones;
        hull.lose(lost | off);
        HullState now = o->now;
        now.gone = hull.lost();
        silence(*o, [&](entt::entity e) { for (u32 i = 0; i < n; ++i) if (off.has(i) && zone[i] == e) return true; return false; });
        for (u32 i = 0; i < n; ++i) if (off.has(i)) { Zone& z = w_.reg.get<Zone>(zone[i]); hull.structure = std::max(0.f, hull.structure - z.structure); z.structure = z.hold = 0; }
        // The shield net ends where the hull does.
        std::vector<u8> bare(w_.net.size());
        jobs_.for_chunks(u32(bare.size()), 512, Priority::High, [&](u32, u32 begin, u32 end) {
            for (u32 i = begin; i < end; ++i) if (const NetCell& c = w_.net[i]; c.ship.id == ship) bare[i] = !type.first(to_double(c.at + c.normal * 0.2f), to_double(c.at - c.normal * 0.2f), now);
        });
        std::erase_if(w_.net, [&](const NetCell& c) { return bare[size_t(&c - w_.net.data())]; });
        w_.net_table_.rebuild(w_.net);

        // Every part goes on as it moved, plus a push apart that adds up to nothing.
        const Fuel* fuel = w_.reg.try_get<Fuel>(o->rig->e);
        const double tank = fuel ? fuel->mass_kg : type.fuel_kg;
        const Transform place = w_.reg.get<Transform>(o->rig->e);
        const RigidBody motion = w_.reg.get<RigidBody>(o->rig->e);
        const bool weighed = w_.reg.all_of<Mass>(o->rig->e);
        const DVec3 com = weighed ? to_double(w_.reg.get<Mass>(o->rig->e).com_m) : DVec3{}, spin = rotate(o->rot1, to_double(motion.turn_rate_radps));
        struct Part { u32 at; Mass mass; DVec3 push; };
        std::vector<Part> parts;
        const float speed = (rules.separate_mps + rules.separate_small_mps / std::sqrt(std::max(1.f, type.radius_m))) * (hull.destroyed ? 2.f : 1.f);
        DVec3 sum;
        double kg = 0;
        for (const auto& [at, p] : pieces) {
            Part one{at, type.mass_with(tank, ZoneSet::first(n).without(p.zones)), {}};
            const DVec3 away = to_double(one.mass.com_m) - com;
            if (at != main) one.push = rotate(o->rot1, length(away) > 1e-6 ? normalized(away) : DVec3{0, 1, 0}) * (speed * (0.6 + 0.8 * random_unit(w_.seed, ship, Stream::Spread, w_.tick, 100 + at)));
            sum = sum + one.push * one.mass.mass_kg;
            kg += one.mass.mass_kg;
            parts.push_back(one);
        }
        w_.reg.get<Hull>(o->rig->e) = hull;
        for (const Part& p : parts) {
            const DVec3 v = motion.velocity_mps + cross(spin, rotate(o->rot1, to_double(p.mass.com_m) - com)) + p.push - sum * (1 / std::max(1e-9, kg));
            if (p.at == main) {
                w_.reg.get<RigidBody>(o->rig->e).velocity_mps = v;
                if (weighed) w_.reg.get<Mass>(o->rig->e) = p.mass;
                continue;
            }
            const ZoneSet zones = pieces[p.at].zones;
            if (float(wrecks) >= rules.most_wrecks) {  // enough of them about: this one goes up in fire
                w_.flashes.push_back({Flash::Burst, ship, to_double(p.mass.com_m), {0, 1, 0}, {}, std::cbrt(float(p.mass.mass_kg / std::max(1.0, kg))) * type.radius_m, 2, 0xffa050});
                std::erase_if(w_.scars, [&](const Scar& s) { return s.ship.id == ship && zones.has(s.zone); });
                continue;
            }
            ++wrecks;
            std::string name;
            do name = std::format("{}_wreck_{}", w_.reg.get<Name>(o->rig->e).id, ++w_.reg.get<Hull>(o->rig->e).pieces); while (w_.id_of("/ships/" + name));
            const std::string side = "wreck", kind = type.id;
            const u64 made = w_.create("ships", name);
            const auto e = w_.find(made);
            w_.reg.emplace_or_replace<Transform>(e, place);
            RigidBody moves{v, motion.turn_rate_radps};
            const float tumble = speed / std::max(1.f, type.length_m) * 4;
            auto dice = [&](u32 k) { return float(random_unit(w_.seed, made, Stream::Spread, w_.tick, k)) * 2 - 1; };
            moves.turn_rate_radps = moves.turn_rate_radps + Vec3{dice(0), dice(1), dice(2)} * tumble;
            w_.reg.emplace_or_replace<RigidBody>(e, moves);
            w_.reg.emplace_or_replace<Ship>(e, Ship{kind, side});
            if (weighed) w_.reg.emplace_or_replace<Mass>(e, p.mass);
            Hull rest;
            rest.destroyed = true;
            rest.structure_max = float(pieces[p.at].weight - std::floor(pieces[p.at].weight / 1e9) * 1e9);
            rest.structure = rest.structure_max;
            rest.lose(ZoneSet::first(n).without(zones));
            for (u32 i = 0; i < type.doors.size(); ++i) if (!type.doors[i].hatch && type.doors[i].tubes < 0) rest.ajar = std::max(rest.ajar, now.open[i]);
            rest.from = {hull.from.id ? hull.from.id : ship};
            w_.reg.emplace_or_replace<Hull>(e, rest);
            for (Scar& s : w_.scars) if (s.ship.id == ship && zones.has(s.zone)) s.ship.id = made;
            Json list = Json::array();
            for (u32 i = 0; i < n; ++i) if (zones.has(i)) list.push_back(type.zones[i].id);
            w_.emit("ship.broke", ship, {{"wreck", "/ships/" + name}, {"zones", std::move(list)}, {"mass_kg", p.mass.mass_kg}});
        }
        std::ranges::stable_sort(w_.scars, {}, [](const Scar& s) { return s.ship.id; });
        if (hull.structure <= 0 && !hull.destroyed) lose(*o);
    }
    for (const u64 id : dust) {
        std::erase_if(w_.scars, [&](const Scar& s) { return s.ship.id == id; });
        w_.destroy(id);
    }
    if (!w_.scars.empty() && w_.tick % 60 == 0)  // marks of ships that are no more
        std::erase_if(w_.scars, [&](const Scar& s) { return w_.find(s.ship.id) == entt::null; });
}

// One hit on the hull at a point of the ship's frame. `along` is the direction of flight as the ship sees it.
Battle::Outcome Battle::hurt(const Body& body, DVec3 at, DVec3 along, const Touch& touch, Blow b, u64 cause) {
    const Vec3 normal = touch.normal;
    const WeaponRules& rules = w_.catalog->rules;
    const float whole = b.pierce + b.blast + b.heat;
    if (const Ship* from = cause ? w_.get<Ship>(cause) : nullptr)  // the crew knows who did that
        if (Pilot* p = w_.reg.try_get<Pilot>(body.rig->e); p && from->side != w_.reg.get<Ship>(body.rig->e).side) { p->angry_at = from->side; p->angry_s = rules.pilots.calm_s; p->hit_by = {cause}; p->hurt_s = 0; }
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
        hurt_turret(body, touch.turret, (b.pierce + b.blast + b.heat) * b.harm);
        w_.emit("weapon.hit", body.rig->id, {{"by", cause ? w_.path_of(cause) : ""}, {"type", damage_type_names()[size_t(b.type)]}, {"zone", body.type->zones[touch.zone].id}, {"turret", w_.reg.get<Name>(touch.turret).id},
                                             {"health_frac", w_.reg.get<Turret>(touch.turret).health_frac}});
        return Outcome::Stopped;
    }
    // What the hull is made of here, and how well it is built.
    const ZoneBox& built = body.type->zones[touch.zone];
    const Material& stuff = w_.catalog->material(built.material);
    float thick = 1, harm = stuff.takes[size_t(b.type)] * built.damage;
    for (size_t i = 0; i < kFaces.size(); ++i) if (built.faces >> i & 1 && dot(normal, kFaces[i].second) > 0.5f) { thick = built.face_armour; harm *= built.face_damage; break; }
    const auto& looks = rules.hull;
    const float wide = looks.mark_m * std::pow(std::max(0.05f, b.pierce + b.blast + b.heat), looks.mark_power) * rules.types[size_t(b.type)].mark;
    const float glow = std::min(3.f, (b.heat * 2.2f + b.blast * 0.8f + b.pierce * 0.4f) / std::max(1e-3f, b.pierce + b.blast + b.heat));

    const entt::entity hit = zone_of(body, touch.zone);
    if (hit == entt::null) {  // a wreck
        flash(Flash::Hull, size, 1);
        mark(body.rig->id, touch.zone, u32(b.type), body.type->when_shut(touch.zone, to_float(at), body.now), normal, wide, 0.6f, glow);
        if (Hull& rest = w_.reg.get<Hull>(body.rig->e); rest.from.id && rest.structure > 0) {  // a piece can be shot to dust, so it is no shield for ever
            rest.structure = std::max(0.f, rest.structure - (b.pierce + b.blast + b.heat) * b.harm * harm);
            if (rest.structure <= 0) rest.loose = true;
        }
        return Outcome::Stopped;
    }
    harm *= b.harm;
    b.pierce *= harm;
    b.blast *= harm;
    b.heat *= harm;
    Zone& z = w_.reg.get<Zone>(hit);

    // Plasma warms the plate where it lands. A hot plate is soft; past its melting point it thins.
    const auto& heat = rules.heat;
    if (b.heat > 0) {
        const Vec3 s = z.high - z.low;
        const float patch = std::clamp(std::sqrt(std::max({s.x * s.y, s.x * s.z, s.y * s.z})), 1.f, heat.patch_m);
        z.temperature_k += stuff.warms * heat.kelvin_per_heat * b.heat / (std::max(0.5f, z.armour_max_mm) * patch);
        if (const float melts = heat.melt_k * stuff.melts; z.temperature_k > melts) {
            const float over = z.temperature_k - melts;
            z.temperature_k = melts;
            if (z.armour_mm > 0) z.armour_mm = std::max(0.f, z.armour_mm - z.armour_max_mm * over / heat.melt_whole_plate_k);
            wound(body, hit, b.heat * (1 - z.armour_mm / std::max(0.5f, z.armour_max_mm)));  // the walls behind burn
        }
    }

    const float soft = 1 - heat.soft_share * std::clamp((z.temperature_k - heat.soften_k * stuff.melts) / ((heat.melt_k - heat.soften_k) * stuff.melts), 0.f, 1.f);
    const float plate = z.structure > 0 ? z.armour_mm * thick * soft : 0;  // a gutted zone no longer stops anything
    const float slant = std::max(0.17f, float(-dot(along, to_double(normal))));
    // Small ships fly close enough to pick seams, vents and windows, so part of what they shoot gets past any armour.
    const float f = plate <= 0 || b.penetration_mm >= 3 * plate ? 1.f : std::max(b.through, std::clamp((b.penetration_mm / (plate / slant) - 0.8f) / 0.4f, 0.f, 1.f));
    if (rules.types[size_t(b.type)].ricochets && slant < 0.342f && b.penetration_mm < 3 * plate) {  // more than 70 degrees off
        flash(Flash::Ricochet, size, 0);
        mark(body.rig->id, touch.zone, u32(b.type), body.type->when_shut(touch.zone, to_float(at), body.now), normal, wide * 0.6f, 0, 0.3f);
        return Outcome::Glanced;
    }
    flash(Flash::Hull, size, std::clamp((b.heat * 2 + whole * 0.3f) / 10, 0.2f, 3.f));
    mark(body.rig->id, touch.zone, u32(b.type), body.type->when_shut(touch.zone, to_float(at), body.now), normal, wide, f, glow);
    wound(body, hit, (b.pierce + b.blast) * (1 - f) * 0.1f);  // chips the outside

    const double depth = b.depth_m * f;
    if (b.pierce > 0 && f > 0 && depth > 0) {
        for (const auto e : body.rig->zones) {
            const Zone& one = w_.reg.get<Zone>(e);
            if (const double in = inside_box(at, along, depth, one.low, one.high); in > 0) wound(body, e, float(b.pierce * f * in / b.depth_m / f));  // what leaves the far side is wasted
        }
        const double reach = std::clamp(body.type->length_m * 0.04, 0.4, 40.0);
        for (const auto* list : {&body.rig->engines, &body.rig->guns, &body.rig->launchers})
            for (const auto p : *list) {
                const DVec3 to = to_double(place_of(p)) - at;
                if (length(to - along * std::clamp(dot(to, along), 0.0, depth)) < reach) hurt_part(body, p, b.pierce * f);
            }
        for (const auto p : body.rig->modules) {
            const Module& m = w_.reg.get<Module>(p);
            const DVec3 to = to_double(m.pos_m) - at;
            if (m.index < body.type->modules.size() && length(to - along * std::clamp(dot(to, along), 0.0, depth)) < body.type->modules[m.index].size_m * 0.5) hurt_module(body, p, b.pierce * f);
        }
    }
    if (b.blast > 0) {
        // Bursts inside if it got through; otherwise on the plate, where most of it is lost.
        const DVec3 centre = at + along * (b.fuse_depth_m * f);
        const float power = b.blast * (0.25f + 0.75f * f);
        blast_inside(body, centre, power, b.radius_m);
        w_.flashes.push_back({Flash::Burst, body.rig->id, at, normal, {}, b.radius_m * 0.6f, 1, b.colour});
    }
    w_.emit("weapon.hit", body.rig->id, {{"by", cause ? w_.path_of(cause) : ""}, {"type", damage_type_names()[size_t(b.type)]}, {"zone", w_.reg.get<Name>(hit).id}, {"through", std::round(f * 100) / 100},
                                         {"hull_frac", w_.reg.get<Hull>(body.rig->e).structure / std::max(1.f, w_.reg.get<Hull>(body.rig->e).structure_max)}});
    return Outcome::Stopped;
}

}  // namespace ssg
