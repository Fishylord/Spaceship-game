// Hangars: small ships leave them one after the other, come back, are pulled in by a tractor beam, made ready again and sent out.
// A craft that waits inside is only a number. One that comes back stays a ship, but nobody can see or hit it while it is inside.
// See docs/02-simulation/ship-systems/hangars.md.
#include "sim/command.h"

namespace ssg {
namespace {
constexpr float kDt = float(kTickSeconds), kPullS = 3, kClearS = 4, kStayOpenS = 8, kWideOpen = 0.98f, kSeesComingM = 4000;
}

std::optional<Mouth> mouth_of(const World& w, u64 carrier, const Hangar& hangar) {
    const Ship* s = w.get<Ship>(carrier);
    const auto type = s ? w.catalog->ships.find(s->type) : w.catalog->ships.end();
    const Hull* hull = w.get<Hull>(carrier);
    if (hangar.lost || type == w.catalog->ships.end() || hangar.index >= type->second.hangars.size() || !hull || hull->destroyed) return std::nullopt;
    const HangarType& h = type->second.hangars[hangar.index];
    const Transform& t = *w.get<Transform>(carrier);
    const RigidBody& b = *w.get<RigidBody>(carrier);
    const Mass* mass = w.get<Mass>(carrier);
    const DQuat rot = normalized(to_double(t.rot));
    const DVec3 arm = to_double(h.pos_m) - (mass ? to_double(mass->com_m) : DVec3{});
    return Mouth{t.pos_m + rotate(rot, to_double(h.pos_m)), rotate(rot, to_double(h.out)), b.velocity_mps + cross(rotate(rot, to_double(b.turn_rate_radps)), rotate(rot, arm))};
}

void make_whole(Tx& tx, u64 ship) {
    World& w = tx.world;
    if (w.get<Hull>(ship)) { Hull& h = tx.edit<Hull>(ship); h.structure = h.structure_max; h.destroyed = h.blind = h.loose = false; h.lose({}); h.power = 1; h.mend = true; }
    if (const auto type = w.catalog->ships.find(w.get<Ship>(ship)->type); type != w.catalog->ships.end() && w.get<Mass>(ship)) {
        const Fuel* fuel = w.get<Fuel>(ship);
        tx.edit<Mass>(ship) = type->second.mass_with(fuel ? fuel->mass_kg : type->second.fuel_kg);
        if (w.get<Shield>(ship)) for (u32 k = 0; k < 6; ++k) {
            float whole = type->second.shield.*Shield::kPower[k];
            for (const auto& m : type->second.modules) if (m.kind == ModuleKind::ShieldProjector && m.covers >> k & 1) whole += m.boost;
            tx.edit<Shield>(ship).*Shield::kPower[k] = type->second.side_power[k] * whole;
        }
    }
    if (w.get<Shield>(ship)) {
        Shield& s = tx.edit<Shield>(ship);
        for (u32 i = 0; i < std::min(6u, s.facings); ++i) s.*Shield::kEnergy[i] = s.most(i);
        s.heat = 0;
        s.mend = true;
    }
    for (const u64 p : w.children(ship)) {
        if (w.get<Zone>(p)) { Zone& z = tx.edit<Zone>(p); z.structure = z.structure_max; z.armour_mm = z.armour_max_mm; z.temperature_k = 300; z.hold = 1; }
        else if (w.get<Module>(p)) { Module& m = tx.edit<Module>(p); m.health_frac = 1; m.fuse_s = -1; }
        else if (w.get<Gun>(p)) tx.edit<Gun>(p).health_frac = 1;
        else if (w.get<Launcher>(p)) tx.edit<Launcher>(p).health_frac = 1;
        else if (w.get<Hangar>(p)) tx.edit<Hangar>(p).lost = false;
        else if (const Turret* t = w.get<Turret>(p); t && t->health_frac < 1) {
            if (t->health_frac <= 0) w.emit("turret.restored", ship, {{"turret", w.get<Name>(p)->id}, {"kind", t->kind}});
            tx.edit<Turret>(p).health_frac = 1;
        } else if (const Engine* e = w.get<Engine>(p); e && e->health_frac < 1) {
            if (e->health_frac <= 0) w.emit("engine.restored", p, {{"cause", "repaired"}});
            tx.edit<Engine>(p).health_frac = 1;
        }
    }
}

void rearm(Tx& tx, u64 ship) {
    World& w = tx.world;
    if (w.get<FireControl>(ship)) { FireControl& f = tx.edit<FireControl>(ship); f.rounds = f.rounds_max; f.launch = 0; }
    for (const u64 p : w.children(ship)) if (w.get<Launcher>(p)) { Launcher& l = tx.edit<Launcher>(p); l.loaded = l.most; l.restocked_s = l.wait_s = 0; }
    if (w.get<Fuel>(ship)) { Fuel& f = tx.edit<Fuel>(ship); f.mass_kg = f.capacity_kg; }
}

// Puts a craft into the opening, moving out of it.
static void let_go(World& w, u64 craft, Berth& berth, const Mouth& mouth, const HangarType& h, DQuat carrier_rot, float side_step) {
    berth.phase = BerthPhase::Leaving;
    berth.timer_s = kClearS;
    berth.asked = false;
    const DVec3 right = rotate(carrier_rot, DVec3{1, 0, 0});
    *w.find_part<Transform>(craft) = {mouth.at + right * double(side_step), to_float(carrier_rot)};
    RigidBody& b = *w.find_part<RigidBody>(craft);
    b.velocity_mps = mouth.velocity + mouth.out * double(h.launch_mps) + rotate(carrier_rot, DVec3{0, 0, -1}) * double(h.launch_mps * 0.8f);
    b.turn_rate_radps = {};
    if (Helm* helm = w.find_part<Helm>(craft)) helm->aim = to_float(rotate(carrier_rot, DVec3{0, 0, -1}));
}

HullState World::hull_state(entt::entity ship, const ShipType& type) const {
    HullState now;
    if (const Hull* hull = reg.try_get<Hull>(ship)) now.gone = hull->lost();
    if (type.doors.empty()) return now;
    if (const Hull* hull = reg.try_get<Hull>(ship); hull && hull->from.id) for (u32 i = 0; i < type.doors.size(); ++i) now.open[i] = type.doors[i].hatch ? 0 : hull->ajar;
    auto eased = [](float x) { return x * x * (3 - 2 * x); };  // heavy doors start and stop slowly
    for (const auto& [e, h, parent] : reg.view<const TubeHatch, const Parent>().each()) {
        if (find(parent.owner.id) != ship) continue;
        for (u32 i = 0; i < type.doors.size(); ++i) if (type.doors[i].tubes == i32(h.index)) now.open[i] = eased(h.open);
    }
    for (const auto& [e, h, parent] : reg.view<const Hangar, const Parent>().each()) {
        if (find(parent.owner.id) != ship) continue;
        for (u32 i = 0; i < type.doors.size(); ++i) if (type.doors[i].hangar == h.index) now.open[i] = eased(type.doors[i].hatch ? h.hatch : h.doors);
    }
    return now;
}

// Opens the doors of a hangar while a craft wants through, and shuts them when none has for a while. A wreck keeps them as they are.
// Few craft use the hatch, if there is one. Returns whether the way is free.
static bool run_doors(Hangar& h, const HangarType& kind, u32 leaving, bool landing, bool passing, bool dead) {
    if (kind.doors_s <= 0) { h.doors = h.hatch = 1; return true; }
    if (dead) return h.doors >= kWideOpen;
    const bool need = leaving || landing || passing;
    h.idle_s = need ? 0.f : std::min(1e3f, h.idle_s + kDt);
    const bool few = kind.hatch_s > 0 && leaving <= kind.hatch_for && !landing;
    bool doors = h.order == DoorOrder::Open, hatch = false;
    if (h.order == DoorOrder::Auto) {
        if (need) (few && h.doors <= 0 ? hatch : doors) = true;
        else if (h.idle_s < kStayOpenS) { doors = h.doors > 0; hatch = h.hatch > 0; }
    }
    auto go = [](float& at, bool open, float seconds) { at = std::clamp(at + (open ? kDt : -kDt) / std::max(0.05f, seconds), 0.f, 1.f); };
    go(h.doors, doors, kind.doors_s);
    if (kind.hatch_s > 0) go(h.hatch, hatch, kind.hatch_s);
    return h.doors >= kWideOpen || h.hatch >= kWideOpen;
}

void run_hangars(World& w) {
    struct One { u64 carrier, id; std::string_view side; const ShipType* type; bool dead = false, free = false; };
    std::vector<One> hangars;
    std::vector<std::pair<u64, entt::entity>> craft;
    std::map<u64, u32> flying;  // by hangar
    std::map<u64, std::set<u32>> taken;  // the places in its squadrons
    for (const Rig& r : w.rigs()) {
        const Hull* hull = w.reg.try_get<Hull>(r.e);
        const Ship* s = w.reg.try_get<Ship>(r.e);
        if (!s || !hull) continue;
        if (const Berth* b = w.reg.try_get<Berth>(r.e); b && !hull->destroyed) {
            if (b->hangar.id && b->home.id) { ++flying[b->hangar.id]; taken[b->hangar.id].insert(b->place); }
            if (b->phase != BerthPhase::Out || b->asked) craft.emplace_back(r.id, r.e);
        }
        if (r.hangars.empty()) continue;
        const auto type = w.catalog->ships.find(s->type);
        if (type == w.catalog->ships.end()) continue;
        for (const auto e : r.hangars) {
            Hangar& h = w.reg.get<Hangar>(e);
            if (h.index >= type->second.hangars.size()) continue;
            const HangarType& kind = type->second.hangars[h.index];
            const u64 id = w.id_of(w.path_of(r.id) + "/hangars/" + kind.id);
            if (!h.lost) {
                bool stands = !hull->destroyed && !hull->lost().has(kind.zone);
                for (const auto z : r.zones) if (w.reg.get<Name>(z).id == type->second.zones[kind.zone].id) stands &= w.reg.get<Zone>(z).structure > 0;
                if (!stands) { w.emit("hangar.lost", r.id, {{"hangar", kind.id}, {"craft_lost", h.stored}}); h.lost = true; h.stored = h.wanted = 0; }
            }
            hangars.push_back({r.id, id, s->side, &type->second, h.lost || hull->destroyed});
        }
    }
    if (hangars.empty() && craft.empty()) return;

    for (One& o : hangars) {
        Hangar& h = *w.find_part<Hangar>(o.id);
        const HangarType& kind = o.type->hangars[h.index];
        bool landing = false, passing = false;
        if (kind.doors_s > 0 && !o.dead) for (const auto& [id, e] : craft) {
            const Berth& b = w.reg.get<Berth>(e);
            if (b.phase == BerthPhase::Out) {  // it wants to land and is on its way here
                const Transform& at = *w.get<Transform>(o.carrier);
                landing |= w.reg.get<Ship>(e).side == o.side && length(w.reg.get<Transform>(e).pos_m - at.pos_m) < o.type->radius_m + kSeesComingM;
            } else if (b.hangar.id == o.id && b.phase == BerthPhase::Leaving) passing = true;
            else if (b.hangar.id == o.id) landing |= b.phase == BerthPhase::Coming || (b.phase == BerthPhase::Inside && !h.recall && !b.called && b.timer_s < kind.doors_s + 1);
        }
        const u32 leaving = h.lost ? 0 : std::min({h.wanted, h.stored, kind.most_out - std::min(kind.most_out, h.out)});
        const float doors = h.doors, hatch = h.hatch;
        o.free = run_doors(h, kind, leaving, landing, passing, o.dead);
        if (kind.doors_s <= 0) continue;
        if ((doors <= 0 && h.doors > 0) || (hatch <= 0 && h.hatch > 0)) w.emit("hangar.opening", o.carrier, {{"hangar", kind.id}, {"hatch", h.doors <= 0}});
        if ((doors > 0 && h.doors <= 0) || (hatch > 0 && h.hatch <= 0 && h.doors <= 0)) w.emit("hangar.closed", o.carrier, {{"hangar", kind.id}});
    }

    std::vector<std::pair<u64, u64>> into_store;  // craft, hangar
    for (const auto& [id, e] : craft) {
        Berth& b = w.reg.get<Berth>(e);
        Hangar* h = b.hangar.id ? w.find_part<Hangar>(b.hangar.id) : nullptr;
        const u64 carrier = h ? w.get<Parent>(b.hangar.id)->owner.id : 0;
        const auto mouth = h ? mouth_of(w, carrier, *h) : std::nullopt;
        const HangarType* kind = nullptr;
        bool free = false;
        for (const One& o : hangars) if (o.id == b.hangar.id) { kind = &o.type->hangars[h->index]; free = o.free; }
        const ShipType* type = [&]() -> const ShipType* { const auto t = w.catalog->ships.find(w.reg.get<Ship>(e).type); return t == w.catalog->ships.end() ? nullptr : &t->second; }();
        const Pilot* pilot = w.reg.try_get<Pilot>(e);
        const bool manned = pilot && pilot->manned;
        if (!type) continue;
        if (b.phase == BerthPhase::Leaving) { b.timer_s -= kDt; if (b.timer_s <= 0) b.phase = BerthPhase::Out; continue; }
        if (b.phase == BerthPhase::Out) {  // it asks to land: whoever of its side can take it
            for (const One& o : hangars) {
                Hangar& to = *w.find_part<Hangar>(o.id);
                const HangarType& k = o.type->hangars[to.index];
                const Hangar* own = b.home.id ? w.get<Hangar>(b.hangar.id) : nullptr;
                if (own && !own->lost && own != &to) continue;  // everyone has a place of their own; guests are taken in anywhere
                const auto m = o.free && o.side == w.reg.get<Ship>(e).side && type->length_m <= k.most_m ? mouth_of(w, o.carrier, to) : std::nullopt;
                if (!m) continue;
                const Transform& t = w.reg.get<Transform>(e);
                const DVec3 d = t.pos_m - m->at;
                if (length(d) > k.catch_m || dot(d, m->out) < 0 || length(w.reg.get<RigidBody>(e).velocity_mps - m->velocity) > 160) continue;
                const Transform& at = *w.get<Transform>(o.carrier);
                b.hangar = {o.id};
                b.phase = BerthPhase::Coming;
                b.timer_s = kPullS;
                b.from = to_float(rotate(conjugate(normalized(to_double(at.rot))), t.pos_m - at.pos_m));
                w.emit("hangar.caught", o.carrier, {{"craft", w.path_of(id)}});
                break;
            }
            continue;
        }
        if (!mouth || !kind) { b.phase = BerthPhase::Out; b.asked = false; b.hangar = {}; continue; }  // the carrier is no more: whoever was still whole gets away
        const DQuat rot = normalized(to_double(w.get<Transform>(carrier)->rot));
        b.timer_s -= kDt;
        // The player's ship waits just below the opening, where there is something to see.
        const DVec3 bay = mouth->at + mouth->out * (manned ? double(type->radius_m) * 1.6 + 22 : -double(type->radius_m) * 0.8);
        const float share = b.phase == BerthPhase::Coming ? std::clamp(1 - b.timer_s / kPullS, 0.f, 1.f) : 1.f, smooth = share * share * (3 - 2 * share);
        const DVec3 start = w.get<Transform>(carrier)->pos_m + rotate(rot, to_double(b.from));
        w.reg.get<Transform>(e).pos_m = start + (bay - start) * double(smooth);
        if (smooth > 0.5f) w.reg.get<Transform>(e).rot = to_float(rot);
        w.reg.get<RigidBody>(e) = {mouth->velocity, w.get<RigidBody>(carrier)->turn_rate_radps};
        if (b.timer_s > 0) continue;
        if (b.phase == BerthPhase::Coming) {
            b.phase = BerthPhase::Inside;
            b.timer_s = manned ? std::min(12.f, kind->service_s) : kind->service_s;
            w.emit("hangar.landed", carrier, {{"craft", w.path_of(id)}});
            continue;
        }
        if ((h->recall || b.called) && !manned) { into_store.emplace_back(id, b.hangar.id); continue; }
        if (!free) continue;  // the doors are not open yet
        Tx tx(w);
        make_whole(tx, id);
        rearm(tx, id);
        tx.commit();
        std::erase_if(w.scars, [&](const Scar& c) { return c.ship.id == id; });
        let_go(w, id, w.reg.get<Berth>(e), *mouth, *kind, rot, 0);
        w.emit("hangar.launched", carrier, {{"craft", w.path_of(id)}, {"again", true}});
    }
    for (const auto& [id, hangar] : into_store) {
        ++w.find_part<Hangar>(hangar)->stored;
        if (const auto n = flying.find(hangar); n != flying.end() && n->second) --n->second;
        std::erase_if(w.scars, [&](const Scar& c) { return c.ship.id == id; });
        w.destroy(id);
    }

    for (const One& o : hangars) {
        Hangar& h = *w.find_part<Hangar>(o.id);
        const HangarType kind = o.type->hangars[h.index];
        const auto n = flying.find(o.id);
        h.out = n == flying.end() ? 0 : n->second;
        h.wait_s = std::max(0.f, h.wait_s - kDt);
        if (h.lost || !h.wanted || h.wait_s > 0) continue;
        const auto type = w.catalog->ships.find(kind.craft);
        const auto mouth = mouth_of(w, o.carrier, h);
        if (!h.stored || type == w.catalog->ships.end()) { h.wanted = 0; continue; }
        if (h.out >= kind.most_out || !mouth || !o.free) continue;
        // The first free place, of the squadrons that are to be filled.
        const u32 size = squadron_size(kind);
        u32 place = 0;
        auto free = [&](bool any) { for (place = 0; place < kind.most_out; ++place) if (!taken[o.id].contains(place) && (any ? !(w.wing(o.id, place / size) && w.wing(o.id, place / size)->task == WingTask::Home) : h.squads >> (place / size) & 1)) return true; return false; };
        if (h.squads && !free(false)) { h.squads = h.wanted = 0; continue; }
        if (!h.squads && !free(true)) continue;
        taken[o.id].insert(place);
        --h.stored;
        --h.wanted;
        if (!h.wanted) h.squads = 0;
        ++h.out;
        h.wait_s = kind.launch_s;
        std::string name;
        do name = std::format("{}_{}", w.get<Name>(o.carrier)->id, ++h.made); while (w.id_of("/ships/" + name));
        const u32 turn = h.made;
        const Ship side{kind.craft, w.get<Ship>(o.carrier)->side};
        const Pilot* captain = w.get<Pilot>(o.carrier);
        const Stance stance = !captain || captain->manned || captain->stance == Stance::None ? Stance::Hostile : captain->stance;
        const DQuat rot = normalized(to_double(w.get<Transform>(o.carrier)->rot));
        Tx tx(w);
        const u64 id = tx.create("ships", name);
        tx.edit<Transform>(id) = {mouth->at, to_float(rot)};
        tx.edit<RigidBody>(id) = {mouth->velocity, {}};
        tx.edit<Ship>(id) = side;
        fit_out(tx, id, type->second);
        tx.edit<Pilot>(id).stance = stance;
        if (captain && !captain->manned) tx.edit<Pilot>(id).fire = captain->fire;
        Berth& b = tx.edit<Berth>(id);
        b.home = {o.carrier};
        b.hangar = {o.id};
        b.place = place;
        tx.commit();
        let_go(w, id, *w.find_part<Berth>(id), *mouth, kind, rot, (float(turn % 3) - 1) * type->second.radius_m * 2.4f);
        w.emit("hangar.launched", o.carrier, {{"craft", "/ships/" + name}, {"again", false}});
    }
}

}  // namespace ssg
