#include "sim/command.h"

namespace ssg {

const char* name_of(CommandKind k) { return k == CommandKind::Intent ? "intent" : k == CommandKind::Edit ? "edit" : "session"; }
const char* name_of(Caller c) {
    constexpr const char* names[] = {"player", "agent", "script", "ai", "test"};
    return names[size_t(c)];
}

Json CommandDef::json() const {
    Json j = {{"name", name}, {"help", help}, {"kind", name_of(kind)}, {"args", type_schema(args)}};
    j["examples"] = Json::array();
    for (const auto& e : examples) j["examples"].push_back({{"cmd", name}, {"args", e}});
    if (!events.empty()) j["events"] = events;
    if (!queries.empty()) j["queries"] = queries;
    return j;
}

namespace {

struct Spawn {
    std::string type, id, side = "neutral";
    Stance stance{};
    DVec3 at;
    Quat face;
    DVec3 velocity;
};
struct Target { EntityRef ship; };
struct SetSide { EntityRef ship; std::string side; };
struct SetStance { EntityRef ship; Stance stance{}; };
struct Man { EntityRef ship; bool on = true; };
struct Nothing {};
struct SetFuel { EntityRef ship; float fuel_frac = 1; };
struct SetKinematics {
    EntityRef ship;
    std::optional<DVec3> at;
    std::optional<Quat> face;
    std::optional<DVec3> velocity;
    std::optional<float> pitch_dps, yaw_dps, roll_dps;
};

bool valid_id(const std::string& id) {
    return !id.empty() && id.size() <= 40 && std::ranges::all_of(id, [](char c) { return (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_'; });
}

}  // namespace

// Zones, shields, guns and turrets. What was there keeps its damage, as a share.
static void fit_battle(Tx& tx, u64 id, const ShipType& type) {
    World& w = tx.world;
    const std::string base = w.path_of(id);
    std::set<u64> kept;
    auto part = [&](const char* group, const std::string& name) {
        u64 p = w.id_of(base + "/" + group + "/" + name);
        if (!p) p = tx.create(group, name, id);
        kept.insert(p);
        return p;
    };
    auto share = [](float now, float most) { return most > 0 ? now / most : 1.f; };
    {
        const Hull old = w.get<Hull>(id) ? *w.get<Hull>(id) : Hull{};
        Hull h = old;
        h.structure = type.hull_structure * share(old.structure, old.structure_max);
        h.structure_max = type.hull_structure;
        tx.edit<Hull>(id) = h;
    }
    std::array<float, 6> boost{};
    for (u32 i = 0; i < type.modules.size(); ++i) {
        const ModuleType& m = type.modules[i];
        const u64 p = part("modules", m.id);
        const Module old = w.get<Module>(p) ? *w.get<Module>(p) : Module{};
        tx.edit<Module>(p) = {m.kind, i, m.pos_m, m.hp, old.health_frac, old.fuse_s};
        if (m.kind == ModuleKind::ShieldProjector) for (u32 k = 0; k < 6; ++k) if (m.covers >> k & 1) boost[k] += m.boost * old.health_frac;
    }
    if (type.shield.strength > 0) {
        Shield s = type.shield;
        for (u32 k = 0; k < 6; ++k) s.*Shield::kPower[k] = type.side_power[k] * (type.shield.*Shield::kPower[k] + boost[k]);
        const Shield old = w.get<Shield>(id) ? *w.get<Shield>(id) : Shield{};
        const bool six = s.facings >= 6, two = s.facings == 2;
        for (u32 k = 0; k < 6; ++k) s.*Shield::kEnergy[k] = k == 0 || six || (two && k == 1) ? s.most(k) * share(old.*Shield::kEnergy[k], old.most(k)) : 0;
        for (const auto f : Shield::kQuiet) s.*f = old.strength > 0 ? old.*f : 1e3f;
        s.heat = old.heat;
        s.mend = old.mend;
        tx.edit<Shield>(id) = s;
    }
    for (const auto& z : type.zones) {
        const u64 p = part("zones", z.id);
        const Zone old = w.get<Zone>(p) ? *w.get<Zone>(p) : Zone{};
        tx.edit<Zone>(p) = {z.low, z.high, z.structure * share(old.structure, old.structure_max), z.structure, type.armour_mm * z.armour * share(old.armour_mm, old.armour_max_mm), type.armour_mm * z.armour, old.temperature_k, old.hold};
    }
    for (const auto& g : type.guns) {
        const u64 p = part("guns", g.id);
        const Gun old = w.get<Gun>(p) ? *w.get<Gun>(p) : Gun{};
        const bool fits = old.weapon == g.weapon || std::ranges::find(g.can_fit, old.weapon) != g.can_fit.end();
        tx.edit<Gun>(p) = {g.pos_m, fits ? old.weapon : g.weapon, type.gun_hp > 0 ? type.gun_hp : 1, old.health_frac, old.wait_s};
    }
    for (const auto& g : type.launchers) {
        const u64 p = part("launchers", g.id);
        const Launcher old = w.get<Launcher>(p) ? *w.get<Launcher>(p) : Launcher{};
        const u32 loaded = old.most ? u32(std::lround(double(g.rounds) * old.loaded / old.most)) : g.rounds;
        tx.edit<Launcher>(p) = {g.pos_m, g.axis, g.weapon, g.hp, old.health_frac, loaded, g.rounds, old.wait_s, g.restock_s, old.restocked_s, g.hatch};
    }
    for (u32 i = 0; i < type.tube_hatches.size(); ++i) tx.edit<TubeHatch>(part("hatches", type.tube_hatches[i].id)).index = i;
    for (u32 i = 0; i < type.hangars.size(); ++i) {
        const HangarType& g = type.hangars[i];
        const u64 p = part("hangars", g.id);
        const bool was = w.get<Hangar>(p) != nullptr;
        Hangar& h = tx.edit<Hangar>(p);
        h.index = i;
        if (!was) h.stored = g.count;
    }
    for (u32 i = 0; i < type.turrets.size(); ++i) {
        const TurretType& u = type.turrets[i];
        const u64 p = part("turrets", u.id);
        const Turret old = w.get<Turret>(p) ? *w.get<Turret>(p) : Turret{};
        tx.edit<Turret>(p) = {type.turret_kinds[u.kind].id, i, u.pos_m, u.up, u.heading_deg, type.turret_kinds[u.kind].hp, old.health_frac, old.hp_max > 0 ? old.turn_deg : u.heading_deg, old.hp_max > 0 ? old.raise_deg : std::clamp(arc_at(u.barrel_free, u.heading_deg), 0.f, type.turret_kinds[u.kind].highest_deg), 0, 0, old.wait_s, TurretState::Rest, {}, 0};
    }
    if ((!type.guns.empty() || !type.launchers.empty() || type.armed()) && !w.get<FireControl>(id)) tx.edit<FireControl>(id) = {};
    if (const FireControl* f = w.get<FireControl>(id); f && f->rounds_max != type.gun_rounds) {
        const double left = f->rounds_max ? double(f->rounds) / f->rounds_max : 1;
        FireControl& to = tx.edit<FireControl>(id);
        to.rounds_max = type.gun_rounds;
        to.rounds = u32(std::lround(left * type.gun_rounds));
    }
    if (type.radius_m < 60 && !w.get<Berth>(id)) tx.edit<Berth>(id) = {};
    for (const u64 p : w.children(id)) if ((w.get<Zone>(p) || w.get<Gun>(p) || w.get<Turret>(p) || w.get<Module>(p) || w.get<Launcher>(p) || w.get<TubeHatch>(p) || w.get<Hangar>(p)) && !kept.contains(p)) tx.destroy(p);
}

void fit_out(Tx& tx, u64 id, const ShipType& type) {
    World& w = tx.world;
    if (const Hull* h = w.get<Hull>(id); h && h->from.id) return;  // a wreck has nothing to fit
    fit_battle(tx, id, type);
    if (!w.get<Pilot>(id)) tx.edit<Pilot>(id) = {};
    const ZoneSet gone = w.get<Hull>(id)->lost();
    if (type.mass_kg > 0) {
        double fuel = type.fuel_kg;
        if (type.fuel_kg > 0) {
            const Fuel* old = w.get<Fuel>(id);
            if (old && old->capacity_kg > 0) fuel = type.fuel_kg * old->mass_kg / old->capacity_kg;
            double installed = 0;
            for (const auto& e : type.engines) if (!e.thruster) installed += e.force_max_n;
            tx.edit<Fuel>(id) = {fuel, type.fuel_kg, installed > 0 ? type.fuel_kg / type.endurance_s : 0, fuel};
        }
        tx.edit<Mass>(id) = type.mass_with(fuel, gone);
    }
    if (!type.handling || type.engines.empty()) return;
    tx.edit<Handling>(id) = *type.handling;
    const Torquers* gyros = w.get<Torquers>(id);
    const Vec3 output = gyros ? gyros->output_nm : Vec3{};
    tx.edit<Torquers>(id) = type.torquers;
    tx.edit<Torquers>(id).output_nm = output;
    if (!w.get<Helm>(id)) tx.edit<Helm>(id) = {};
    if (!w.get<FlightComputer>(id)) tx.edit<FlightComputer>(id) = {};

    const std::string base = w.path_of(id);
    std::set<u64> kept;
    for (const auto& e : type.engines) {
        const std::string group = e.thruster ? "thrusters" : "engines";
        u64 part = w.id_of(base + "/" + group + "/" + e.id);
        if (!part) part = tx.create(group, e.id, id);
        kept.insert(part);
        Engine& engine = tx.edit<Engine>(part);  // a new one is whole; one that was there keeps its damage
        engine.pos_m = e.pos_m;
        engine.axis = e.axis;
        engine.force_max_n = e.force_max_n;
        engine.thruster = e.thruster;
        engine.reverse_frac = e.reverse_frac;
        if (e.gimbal_deg > 0) {
            Gimbal& g = tx.edit<Gimbal>(part);
            g.max_deg = e.gimbal_deg;
            g.slew_dps = e.gimbal_dps;
        }
    }
    for (const u64 part : w.children(id)) if (w.get<Engine>(part) && !kept.contains(part)) tx.destroy(part);
}

void register_ship_commands(CommandRegistry& r) {
    {
        auto c = r.add<Spawn>("ship.spawn", CommandKind::Edit, "Creates a ship from its ship file.");
        c.arg("type", &Spawn::type).need().doc("Folder name in data/ships, such as x_wing_t65b");
        c.arg("id", &Spawn::id).need().doc("New name: lowercase letters, digits and underscores");
        c.arg("side", &Spawn::side).doc("Its team. Ships of other teams are enemies");
        c.arg("stance", &Spawn::stance).one_of({"none", "neutral", "hostile", "passive"}).doc("Who flies it: nobody, or a pilot. neutral: fights only those who hit it. hostile: attacks every other team. passive: runs and shoots back");
        c.arg("at", &Spawn::at).in("m").doc("Position in the star system");
        c.arg("face", &Spawn::face).doc("Direction the nose points");
        c.arg("velocity", &Spawn::velocity).in("mps").doc("Starting velocity");
        c.example({{"type", "x_wing_t65b"}, {"id", "red_1"}, {"side", "rebel"}, {"at", {{"right_m", 0}, {"up_m", 50}, {"fwd_m", 200}}}, {"face", {{"yaw_deg", 90}}}});
        c.raises({"ship.spawned"}).see({"/ships/<id>", "/data/ships"});
        c.check([](Context& x, const Spawn& a) {
            const auto& ships = x.world.catalog->ships;
            if (!ships.contains(a.type)) {
                std::vector<std::string> names;
                for (const auto& [id, t] : ships) names.push_back(id);
                Result e = fail("unknown_target", std::format("There is no ship type '{}'.", a.type), "type");
                e.error->did_you_mean = closest(a.type, names);
                e.error->detail = {{"types", names}};
                return e;
            }
            if (!valid_id(a.id)) return fail("bad_argument", "'id' may only have lowercase letters, digits and underscores, and at most 40 of them.", "id");
            if (x.world.id_of("/ships/" + a.id)) return fail("precondition_failed", std::format("/ships/{} already exists.", a.id), "id");
            return ok();
        });
        c.apply([](Context& x, const Spawn& a) {
            const u64 id = x.tx->create("ships", a.id);
            x.tx->edit<Transform>(id) = {a.at, a.face};
            x.tx->edit<RigidBody>(id) = {a.velocity, {}};
            x.tx->edit<Ship>(id) = {a.type, a.side};
            fit_out(*x.tx, id, x.world.catalog->ships.at(a.type));
            x.tx->edit<Pilot>(id).stance = a.stance;
            x.world.emit("ship.spawned", id, {{"type", a.type}, {"side", a.side}});
            return ok({{"path", x.world.path_of(id)}});
        });
    }
    {
        auto c = r.add<Target>("ship.despawn", CommandKind::Edit, "Removes a ship.");
        c.arg("ship", &Target::ship).need().has("Ship");
        c.example({{"ship", "/ships/red_1"}}).raises({"ship.despawned"});
        c.apply([](Context& x, const Target& a) {
            x.world.emit("ship.despawned", a.ship.id);
            x.tx->destroy(a.ship.id);
            return ok();
        });
    }
    {
        auto c = r.add<Nothing>("ship.despawn_all", CommandKind::Edit, "Removes every ship and wreck, and every shot in flight.");
        c.example(Json::object());
        c.apply([](Context& x, const Nothing&) {
            std::vector<u64> all;
            for (const auto& [id, e] : x.world.ordered()) if (x.world.reg.all_of<Ship>(e)) all.push_back(id);
            for (const u64 id : all) x.tx->destroy(id);
            ++x.world.swept;
            if (!x.world.missiles.empty()) {
                x.tx->on_undo([old = x.world.missiles](World& w) { w.missiles = old; }, [](World& w) { w.missiles.clear(); });
                x.world.missiles.clear();
            }
            if (!x.world.shots.empty()) {
                x.tx->on_undo([old = x.world.shots](World& w) { w.shots = old; }, [](World& w) { w.shots.clear(); });
                x.world.shots.clear();
            }
            return ok({{"removed", all.size()}});
        });
    }
    {
        auto c = r.add<SetSide>("ship.set_side", CommandKind::Edit, "Puts a ship in another team. Turrets and pilots never aim at their own team.");
        c.arg("ship", &SetSide::ship).need().has("Ship");
        c.arg("side", &SetSide::side).need().doc("Such as rebel or empire; the teams of the battle screen are in data/battle.json");
        c.example({{"ship", "/ships/red_1"}, {"side", "empire"}}).see({"/ships/<id>/Ship"});
        c.check([](Context&, const SetSide& a) { return valid_id(a.side) ? ok() : fail("bad_argument", "'side' may only have lowercase letters, digits and underscores, and at most 40 of them.", "side"); });
        c.apply([](Context& x, const SetSide& a) { x.tx->edit<Ship>(a.ship.id).side = a.side; return ok(); });
    }
    {
        auto c = r.add<SetStance>("pilot.set_stance", CommandKind::Edit, "Says how the pilot of a ship behaves while the player does not fly it.");
        c.arg("ship", &SetStance::ship).need().has("Pilot");
        c.arg("stance", &SetStance::stance).need().one_of({"none", "neutral", "hostile", "passive"}).doc("none: nobody flies it. neutral: fights only those who hit it. hostile: attacks every other team. passive: runs and shoots back");
        c.example({{"ship", "/ships/red_1"}, {"stance", "hostile"}}).see({"/ships/<id>/Pilot"});
        c.apply([](Context& x, const SetStance& a) {
            Pilot& p = x.tx->edit<Pilot>(a.ship.id);
            const bool manned = p.manned;
            p = {};
            p.stance = a.stance;
            p.manned = manned;
            if (a.stance == Stance::None && !manned && x.world.get<Helm>(a.ship.id)) x.tx->edit<Helm>(a.ship.id) = {};
            if (a.stance == Stance::None && !manned && x.world.get<FireControl>(a.ship.id)) { FireControl& f = x.tx->edit<FireControl>(a.ship.id); f.firing = f.locked = false; f.self_choose = SelfChoose::Off; }
            return ok();
        });
    }
    {
        auto c = r.add<Man>("pilot.set_manned", CommandKind::Intent, "The player takes the controls of a ship, or gives them back to its pilot.");
        c.arg("ship", &Man::ship).need().has("Ship");
        c.arg("on", &Man::on);
        c.example({{"ship", "/ships/red_1"}, {"on", true}}).see({"/ships/<id>/Pilot"});
        c.apply([](Context& x, const Man& a) {
            Pilot* p = x.world.find_part<Pilot>(a.ship.id);
            if (!p || p->manned == a.on) return ok();
            p->manned = a.on;
            p->foe = {};
            p->settled = false;
            if (a.on && p->stance != Stance::None) {  // what the pilot was doing ends; idle turrets go on looking after themselves
                if (Helm* h = x.world.find_part<Helm>(a.ship.id)) { const float throttle = std::max(0.f, h->throttle); *h = {}; h->engaged = true; h->throttle = throttle; }
                if (FireControl* f = x.world.find_part<FireControl>(a.ship.id)) { f->firing = f->locked = false; f->target = {}; f->self_choose = SelfChoose::Idle; }
            }
            return ok();
        });
    }
    {
        auto c = r.add<SetFuel>("ship.set_fuel", CommandKind::Edit, "Sets how full the tanks are. For tests and scenarios.");
        c.arg("ship", &SetFuel::ship).need().has("Fuel");
        c.arg("fuel_frac", &SetFuel::fuel_frac).need().range(0, 1).doc("1 is full");
        c.example({{"ship", "/ships/red_1"}, {"fuel_frac", 0.5}}).raises({"ship.mass_changed"}).see({"/ships/<id>/Fuel", "/ships/<id>/Mass"});
        c.apply([](Context& x, const SetFuel& a) {
            Fuel& f = x.tx->edit<Fuel>(a.ship.id);
            f.mass_kg = f.weighed_kg = f.capacity_kg * a.fuel_frac;
            Mass& m = x.tx->edit<Mass>(a.ship.id);
            const double before = m.mass_kg;
            const auto& ships = x.world.catalog->ships;
            if (const auto type = ships.find(x.world.get<Ship>(a.ship.id)->type); type != ships.end()) m = type->second.mass_with(f.mass_kg, x.world.get<Hull>(a.ship.id) ? x.world.get<Hull>(a.ship.id)->lost() : ZoneSet{});
            x.world.emit("ship.mass_changed", a.ship.id, {{"before_kg", before}, {"after_kg", m.mass_kg}, {"cause", "fuel"}});
            return ok({{"mass_kg", m.mass_kg}});
        });
    }
    {
        auto c = r.add<SetKinematics>("ship.set_kinematics", CommandKind::Edit, "Places a ship and sets its motion. For tests and scenarios. Parts left out stay as they are.");
        c.arg("ship", &SetKinematics::ship).need().has("Ship");
        c.arg("at", &SetKinematics::at).in("m").doc("Position in the star system");
        c.arg("face", &SetKinematics::face).doc("Direction the nose points");
        c.arg("velocity", &SetKinematics::velocity).in("mps").doc("Velocity");
        c.arg("pitch_dps", &SetKinematics::pitch_dps).range(-2000, 2000).doc("Turn rate, nose up");
        c.arg("yaw_dps", &SetKinematics::yaw_dps).range(-2000, 2000).doc("Turn rate, nose right");
        c.arg("roll_dps", &SetKinematics::roll_dps).range(-2000, 2000).doc("Turn rate, right wing down");
        c.example({{"ship", "/ships/red_1"}, {"velocity", {{"fwd_mps", 100}}}, {"yaw_dps", 30}});
        c.apply([](Context& x, const SetKinematics& a) {
            auto& t = x.tx->edit<Transform>(a.ship.id);
            auto& b = x.tx->edit<RigidBody>(a.ship.id);
            if (a.at) t.pos_m = *a.at;
            if (a.face) t.rot = *a.face;
            if (a.velocity) b.velocity_mps = *a.velocity;
            if (a.pitch_dps) b.turn_rate_radps.x = *a.pitch_dps * kRadPerDeg;
            if (a.yaw_dps) b.turn_rate_radps.y = -*a.yaw_dps * kRadPerDeg;
            if (a.roll_dps) b.turn_rate_radps.z = -*a.roll_dps * kRadPerDeg;
            return ok();
        });
    }
}

}  // namespace ssg
