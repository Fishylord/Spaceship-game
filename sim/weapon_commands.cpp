#include "sim/command.h"

namespace ssg {
namespace {
struct Fire { EntityRef ship; bool on = true; };
struct Select { EntityRef ship; std::string weapon; };
struct Launch { std::string weapon; DVec3 at, velocity; EntityRef owner; };
struct Whole { EntityRef ship; };
struct Choose { EntityRef ship; std::optional<SelfChoose> mode; };
struct Aim { EntityRef ship; std::optional<DVec3> point; };
struct Lock { EntityRef ship, target; };
struct OnZone { EntityRef ship; std::string part; };

Result no_weapon(const World& w, const std::string& name) {
    std::vector<std::string> all;
    for (const auto& [id, t] : w.catalog->weapons) all.push_back(id);
    Result r = fail("unknown_target", std::format("There is no weapon called '{}'.", name), "weapon");
    r.error->did_you_mean = closest(name, all);
    r.error->detail = {{"weapons", all}};
    return r;
}
Result no_part(const World& w, u64 ship, const std::string& name, const char* arg, const std::function<bool(u64)>& is) {
    std::vector<std::string> all;
    for (const u64 p : w.children(ship)) if (is(p)) all.push_back(w.get<Name>(p)->id);
    Result r = fail("unknown_target", std::format("This ship has no {} called '{}'.", arg, name), arg);
    r.error->did_you_mean = closest(name, all);
    r.error->detail = {{"known", all}};
    return r;
}
}  // namespace

void register_weapon_commands(CommandRegistry& r) {
    using K = CommandKind;
    {
        auto c = r.add<Fire>("weapon.fire", K::Intent, "Holds or lets go of the trigger.");
        c.arg("ship", &Fire::ship).need().has("FireControl");
        c.arg("on", &Fire::on);
        c.example({{"ship", "/ships/red_1"}, {"on", true}}).raises({"weapon.hit", "shield.down", "zone.gutted", "ship.destroyed"}).see({"/ships/<id>/weapons"});
        c.apply([](Context& x, const Fire& a) { x.world.find_part<FireControl>(a.ship.id)->firing = a.on; return ok(); });
    }
    {
        auto c = r.add<Fire>("weapon.set_adjust", K::Intent, "Switches fire adjustment: the computer leads the target and spreads shots over where it could be. Off: guns fire straight ahead.");
        c.arg("ship", &Fire::ship).need().has("FireControl");
        c.arg("on", &Fire::on);
        c.example({{"ship", "/ships/red_1"}, {"on", false}}).see({"/ships/<id>/weapons", "/ships/<id>/FireControl"});
        c.apply([](Context& x, const Fire& a) { x.world.find_part<FireControl>(a.ship.id)->adjust = a.on; return ok({{"adjust", a.on}}); });
    }
    {
        auto c = r.add<Aim>("weapon.aim", K::Intent, "Points the turrets at a spot. Each turns there as fast as it can and stays clear of its own hull. Without a point they go back to rest.");
        c.arg("ship", &Aim::ship).need().has("FireControl");
        c.arg("point", &Aim::point).in("m").doc("From the ship, in the axes of the star system");
        c.example({{"ship", "/ships/red_1"}, {"point", {{"fwd_m", 8000}}}}).see({"/ships/<id>/turrets", "/ships/<id>/weapons"});
        c.apply([](Context& x, const Aim& a) {
            FireControl& f = *x.world.find_part<FireControl>(a.ship.id);
            f.looking = a.point.has_value();
            f.look = a.point ? to_float(*a.point) : Vec3{};
            return ok();
        });
    }
    {
        auto c = r.add<Lock>("weapon.set_target", K::Intent, "Locks a target. The computer reckons distance, flight time and movement for it, wherever the ship points, until it is let go, destroyed or far out of range.");
        c.arg("ship", &Lock::ship).need().has("FireControl");
        c.arg("target", &Lock::target).need().has("Ship");
        c.example({{"ship", "/ships/red_1"}, {"target", "/ships/tie_1"}}).raises({"target.lost"}).see({"/ships/<id>/weapons"});
        c.apply([](Context& x, const Lock& a) {
            if (a.ship.id == a.target.id) return fail("bad_argument", "A ship cannot lock itself.", "target");
            FireControl& f = *x.world.find_part<FireControl>(a.ship.id);
            if (f.target.id != a.target.id) { f.target = a.target; f.track_s = 0; f.seen_accel = {}; f.seen_velocity = x.world.get<RigidBody>(a.target.id)->velocity_mps; }
            f.locked = true;
            return ok({{"target", x.world.path_of(a.target.id)}});
        });
    }
    {
        auto c = r.add<Whole>("weapon.clear_target", K::Intent, "Lets go of a locked target. The computer goes back to whatever is closest to the line of fire.");
        c.arg("ship", &Whole::ship).need().has("FireControl");
        c.example({{"ship", "/ships/red_1"}}).see({"/ships/<id>/weapons"});
        c.apply([](Context& x, const Whole& a) { FireControl& f = *x.world.find_part<FireControl>(a.ship.id); f.locked = false; f.target = {}; return ok(); });
    }
    {
        auto c = r.add<Choose>("weapon.set_self_choose", K::Intent, "Lets turrets pick their own targets and fire, also while the pilot steers. Without a mode it takes the next one.");
        c.arg("ship", &Choose::ship).need().has("FireControl");
        c.arg("mode", &Choose::mode).one_of({"off", "idle", "all"}).doc("idle: only turrets the pilot has not chosen or that cannot reach where the pilot aims. all: every turret");
        c.example({{"ship", "/ships/red_1"}, {"mode", "idle"}}).see({"/ships/<id>/turrets"});
        c.apply([](Context& x, const Choose& a) {
            FireControl& f = *x.world.find_part<FireControl>(a.ship.id);
            f.self_choose = a.mode.value_or(SelfChoose((u8(f.self_choose) + 1) % 3));
            constexpr const char* names[] = {"off", "idle", "all"};
            return ok({{"mode", names[size_t(f.self_choose)]}});
        });
    }
    {
        auto c = r.add<Select>("weapon.select", K::Intent, "Loads another weapon that the ship's guns can fit. On a ship with turrets: chooses whose turrets follow the pilot, 'all' or one weapon. Without a name it takes the next one.");
        c.arg("ship", &Select::ship).need().has("FireControl");
        c.arg("weapon", &Select::weapon).doc("A name in data/weapons.json");
        c.example({{"ship", "/ships/red_1"}, {"weapon", "flak_gun"}}).see({"/ships/<id>/weapons"});
        c.apply([](Context& x, const Select& a) {
            World& w = x.world;
            const auto type = w.catalog->ships.find(w.get<Ship>(a.ship.id)->type);
            if (type != w.catalog->ships.end() && type->second.guns.empty() && type->second.armed()) {
                std::vector<std::string> all{""};
                for (const auto& k : type->second.turret_kinds) if (!k.weapon.empty() && std::ranges::find(all, k.weapon) == all.end()) all.push_back(k.weapon);
                FireControl& f = *w.find_part<FireControl>(a.ship.id);
                const auto at = std::ranges::find(all, a.weapon == "all" ? "" : a.weapon.empty() ? f.chosen : a.weapon);
                if (at == all.end() && !a.weapon.empty()) return fail("precondition_failed", "This ship has no turrets with that weapon.", "weapon");
                f.chosen = !a.weapon.empty() ? *at : at == all.end() || at + 1 == all.end() ? all.front() : *(at + 1);
                return ok({{"weapon", f.chosen.empty() ? "all" : f.chosen}, {"name", f.chosen.empty() ? "All turrets" : w.catalog->weapon(f.chosen)->name}});
            }
            if (!a.weapon.empty() && !w.catalog->weapon(a.weapon)) return no_weapon(w, a.weapon);
            std::string now;
            bool any = false;
            for (const u64 p : w.children(a.ship.id)) {
                Gun* g = w.find_part<Gun>(p);
                if (!g || type == w.catalog->ships.end()) continue;
                for (const auto& t : type->second.guns) {
                    if (t.id != w.get<Name>(p)->id || t.can_fit.empty()) continue;
                    const auto at = std::ranges::find(t.can_fit, a.weapon.empty() ? g->weapon : a.weapon);
                    if (at == t.can_fit.end() && !a.weapon.empty()) continue;
                    g->weapon = !a.weapon.empty() ? a.weapon : at == t.can_fit.end() || at + 1 == t.can_fit.end() ? t.can_fit.front() : *(at + 1);
                    g->wait_s = std::max(g->wait_s, 0.3f);
                    now = g->weapon;
                    any = true;
                }
            }
            if (!any) return fail("precondition_failed", "This ship's guns cannot change to that. See can_fit in its ship file.", "weapon");
            return ok({{"weapon", now}, {"name", w.catalog->weapon(now)->name}});
        });
    }
    {
        auto c = r.add<Launch>("weapon.spawn_projectile", K::Intent, "Puts one shot into space. For tests and scenarios.");
        c.arg("weapon", &Launch::weapon).need();
        c.arg("at", &Launch::at).need().in("m");
        c.arg("velocity", &Launch::velocity).need().in("mps");
        c.arg("owner", &Launch::owner).doc("Who fired it");
        c.example({{"weapon", "fighter_laser"}, {"at", {{"fwd_m", 100}}}, {"velocity", {{"fwd_mps", 1500}}}});
        c.apply([](Context& x, const Launch& a) {
            const WeaponType* t = x.world.catalog->weapon(a.weapon);
            if (!t) return no_weapon(x.world, a.weapon);
            x.world.launch({0, a.owner, t->code, 0, u32(std::ceil(90 * t->range_m / t->speed_mps)), a.at, a.velocity});
            return ok();
        });
    }
    {
        auto c = r.add<OnZone>("damage.detach_zone", K::Intent, "Breaks a zone off its ship, with everything in it. For tests and scenarios.");
        c.arg("ship", &OnZone::ship).need().has("Hull");
        c.arg("zone", &OnZone::part).need().doc("A name in /ships/<id>/zones");
        c.example({{"ship", "/ships/red_1"}, {"zone", "wing_upper_s"}}).raises({"ship.broke"}).see({"/ships/<id>/zones", "/ships/<id>/Hull"});
        c.apply([](Context& x, const OnZone& a) {
            World& w = x.world;
            Zone* z = w.find_part<Zone>(w.id_of(w.path_of(a.ship.id) + "/zones/" + a.part));
            if (!z) return no_part(w, a.ship.id, a.part, "zone", [&](u64 p) { return w.get<Zone>(p) != nullptr; });
            Hull& h = *w.find_part<Hull>(a.ship.id);
            h.structure = std::max(0.f, h.structure - z->structure);
            z->structure = z->hold = 0;
            h.loose = true;
            return ok();
        });
    }
    {
        auto c = r.add<OnZone>("damage.destroy_module", K::Intent, "Destroys one machine inside a ship: a shield projector, reactor, magazine or bridge. Those that explode do so after their fuse. For tests and scenarios.");
        c.arg("ship", &OnZone::ship).need().has("Hull");
        c.arg("module", &OnZone::part).need().doc("A name in /ships/<id>/modules");
        c.example({{"ship", "/ships/red_1"}, {"module", "reactor"}}).raises({"module.exploded"}).see({"/ships/<id>/modules"});
        c.apply([](Context& x, const OnZone& a) {
            World& w = x.world;
            Module* m = w.find_part<Module>(w.id_of(w.path_of(a.ship.id) + "/modules/" + a.part));
            if (!m) return no_part(w, a.ship.id, a.part, "module", [&](u64 p) { return w.get<Module>(p) != nullptr; });
            const auto type = w.catalog->ships.find(w.get<Ship>(a.ship.id)->type);
            m->health_frac = 0;
            if (type != w.catalog->ships.end() && m->index < type->second.modules.size() && type->second.modules[m->index].explodes > 0) m->fuse_s = w.catalog->rules.hull.fuse_s;
            return ok({{"explodes_in_s", std::max(0.f, m->fuse_s)}});
        });
    }
    {
        auto c = r.add<Whole>("damage.repair", K::Edit, "Makes a ship whole again: hull, armour, shields, engines, guns, turrets and machines, with nothing broken off and no marks.");
        c.arg("ship", &Whole::ship).need().has("Ship");
        c.example({{"ship", "/ships/red_1"}}).raises({"engine.restored", "turret.restored"});
        c.apply([](Context& x, const Whole& a) {
            World& w = x.world;
            if (w.get<Hull>(a.ship.id)) { Hull& h = x.tx->edit<Hull>(a.ship.id); h.structure = h.structure_max; h.destroyed = h.blind = h.loose = false; h.gone = 0; h.power = 1; h.mend = true; }
            if (const Hull* h = w.get<Hull>(a.ship.id); h && h->from.id) return fail("precondition_failed", "This is a wreck. Repair the ship it broke off, or remove the wreck with ship.despawn.", "ship");
            if (const auto type = w.catalog->ships.find(w.get<Ship>(a.ship.id)->type); type != w.catalog->ships.end() && w.get<Mass>(a.ship.id)) {
                const Fuel* fuel = w.get<Fuel>(a.ship.id);
                x.tx->edit<Mass>(a.ship.id) = type->second.mass_with(fuel ? fuel->mass_kg : type->second.fuel_kg);
                if (w.get<Shield>(a.ship.id)) for (u32 k = 0; k < 6; ++k) {
                    float whole = type->second.shield.*Shield::kPower[k];
                    for (const auto& m : type->second.modules) if (m.kind == ModuleKind::ShieldProjector && m.covers >> k & 1) whole += m.boost;
                    x.tx->edit<Shield>(a.ship.id).*Shield::kPower[k] = type->second.side_power[k] * whole;
                }
            }
            if (w.get<Shield>(a.ship.id)) {
                Shield& s = x.tx->edit<Shield>(a.ship.id);
                const std::array<float*, 6> all{&s.fore, &s.aft, &s.port, &s.starboard, &s.dorsal, &s.ventral};
                for (u32 i = 0; i < std::min(6u, s.facings); ++i) *all[i] = s.most(i);
                s.heat = 0;
                s.mend = true;
            }
            for (const u64 p : w.children(a.ship.id)) {
                if (w.get<Zone>(p)) { Zone& z = x.tx->edit<Zone>(p); z.structure = z.structure_max; z.armour_mm = z.armour_max_mm; z.temperature_k = 300; z.hold = 1; }
                else if (w.get<Module>(p)) { Module& m = x.tx->edit<Module>(p); m.health_frac = 1; m.fuse_s = -1; }
                else if (w.get<Gun>(p)) x.tx->edit<Gun>(p).health_frac = 1;
                else if (const Turret* t = w.get<Turret>(p); t && t->health_frac < 1) {
                    if (t->health_frac <= 0) w.emit("turret.restored", a.ship.id, {{"turret", w.get<Name>(p)->id}, {"kind", t->kind}});
                    x.tx->edit<Turret>(p).health_frac = 1;
                }
                else if (const Engine* e = w.get<Engine>(p); e && e->health_frac < 1) {
                    if (e->health_frac <= 0) w.emit("engine.restored", p, {{"cause", "repaired"}});
                    x.tx->edit<Engine>(p).health_frac = 1;
                }
            }
            return ok();
        });
    }
}

}  // namespace ssg
