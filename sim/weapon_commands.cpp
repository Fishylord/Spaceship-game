#include "sim/command.h"

namespace ssg {
namespace {
struct Fire { EntityRef ship; bool on = true; };
struct Select { EntityRef ship; std::string weapon; };
struct Launch { std::string weapon; DVec3 at, velocity; EntityRef owner; };
struct Whole { EntityRef ship; };

Result no_weapon(const World& w, const std::string& name) {
    std::vector<std::string> all;
    for (const auto& [id, t] : w.catalog->weapons) all.push_back(id);
    Result r = fail("unknown_target", std::format("There is no weapon called '{}'.", name), "weapon");
    r.error->did_you_mean = closest(name, all);
    r.error->detail = {{"weapons", all}};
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
        auto c = r.add<Select>("weapon.select", K::Intent, "Loads another weapon that the ship's guns can fit. Without a name it takes the next one.");
        c.arg("ship", &Select::ship).need().has("FireControl");
        c.arg("weapon", &Select::weapon).doc("A name in data/weapons.json");
        c.example({{"ship", "/ships/red_1"}, {"weapon", "flak_gun"}}).see({"/ships/<id>/weapons"});
        c.apply([](Context& x, const Select& a) {
            World& w = x.world;
            if (!a.weapon.empty() && !w.catalog->weapon(a.weapon)) return no_weapon(w, a.weapon);
            const auto type = w.catalog->ships.find(w.get<Ship>(a.ship.id)->type);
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
        auto c = r.add<Whole>("damage.repair", K::Edit, "Makes a ship whole again: hull, armour, shields, engines, guns and turrets.");
        c.arg("ship", &Whole::ship).need().has("Ship");
        c.example({{"ship", "/ships/red_1"}}).raises({"engine.restored", "turret.restored"});
        c.apply([](Context& x, const Whole& a) {
            World& w = x.world;
            if (w.get<Hull>(a.ship.id)) { Hull& h = x.tx->edit<Hull>(a.ship.id); h.structure = h.structure_max; h.destroyed = false; }
            if (w.get<Shield>(a.ship.id)) {
                Shield& s = x.tx->edit<Shield>(a.ship.id);
                const std::array<float*, 6> all{&s.fore, &s.aft, &s.port, &s.starboard, &s.dorsal, &s.ventral};
                for (u32 i = 0; i < std::min(6u, s.facings); ++i) *all[i] = s.strength;
                s.heat = 0;
            }
            for (const u64 p : w.children(a.ship.id)) {
                if (w.get<Zone>(p)) { Zone& z = x.tx->edit<Zone>(p); z.structure = z.structure_max; z.armour_mm = z.armour_max_mm; z.temperature_k = 300; }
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
