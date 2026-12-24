#include "sim/command.h"

namespace ssg {
namespace {
struct Fire { EntityRef ship; bool on = true; };
struct Select { EntityRef ship; std::string weapon; };
struct Launch { std::string weapon; DVec3 at, velocity; EntityRef owner; };
struct Whole { EntityRef ship; };
struct Send { EntityRef ship; u32 count = 1; };
struct Guided { std::string weapon; DVec3 at, velocity; Quat face; EntityRef owner, target; std::string side = "neutral"; };
struct Air { float density = 0; };
struct Rounds { EntityRef ship; float share = 1; };
struct Choose { EntityRef ship; std::optional<SelfChoose> mode; };
struct Aim { EntityRef ship; std::optional<DVec3> point; EntityRef on; };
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
        c.arg("point", &Aim::point).in("m").doc("From the ship, in the axes of the star system. With 'on': from that ship, in its own axes");
        c.arg("on", &Aim::on).has("Hull").doc("The ship whose hull is under the reticle: the turrets stay on that place and lead for it");
        c.example({{"ship", "/ships/red_1"}, {"point", {{"fwd_m", 8000}}}}).see({"/ships/<id>/turrets", "/ships/<id>/weapons"});
        c.apply([](Context& x, const Aim& a) {
            if (a.on.id && a.on.id == a.ship.id) return fail("bad_argument", "A ship cannot aim at itself.", "on");
            FireControl& f = *x.world.find_part<FireControl>(a.ship.id);
            f.looking = a.point.has_value();
            f.look_on = a.point ? a.on : EntityRef{};
            f.look = f.look_spot = a.point ? to_float(*a.point) : Vec3{};
            if (f.look_on.id) {
                const Transform &me = *x.world.get<Transform>(a.ship.id), &other = *x.world.get<Transform>(f.look_on.id);
                f.look = to_float(other.pos_m + rotate(normalized(to_double(other.rot)), *a.point) - me.pos_m);
            }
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
        auto c = r.add<Send>("weapon.launch", K::Intent, "Sends off missiles or torpedoes. They follow the target if it has been in view of their seekers for lock_s of the weapon, and fly straight on otherwise.");
        c.arg("ship", &Send::ship).need().has("FireControl");
        c.arg("count", &Send::count).range(1, 100).doc("How many, one tube after the other");
        c.example({{"ship", "/ships/red_1"}, {"count", 2}}).raises({"missile.launched", "missile.hit", "missile.shot_down", "missile.spent"}).see({"/ships/<id>/weapons", "/missiles"});
        c.apply([](Context& x, const Send& a) {
            u32 left = 0, tubes = 0;
            for (const u64 p : x.world.children(a.ship.id)) if (const Launcher* l = x.world.get<Launcher>(p)) { ++tubes; if (l->health_frac > 0) left += l->loaded; }
            if (!tubes) return fail("precondition_failed", "This ship has no missiles or torpedoes.", "ship");
            if (!left) return fail("precondition_failed", "All its tubes are empty or destroyed.", "ship");
            u32& waiting = x.world.find_part<FireControl>(a.ship.id)->launch;
            waiting = std::min(waiting + a.count, left);  // on top of those still in line
            return ok({{"sent", std::min(a.count, left)}, {"left", left - std::min(a.count, left)}});
        });
    }
    {
        auto c = r.add<Guided>("weapon.spawn_missile", K::Intent, "Puts one missile into space, as it leaves its tube. For tests and scenarios.");
        c.arg("weapon", &Guided::weapon).need().doc("One with a flight in data/weapons.json, such as proton_torpedo");
        c.arg("at", &Guided::at).need().in("m");
        c.arg("face", &Guided::face);
        c.arg("velocity", &Guided::velocity).in("mps");
        c.arg("owner", &Guided::owner).doc("Who sent it off; it cannot hit that ship at first");
        c.arg("target", &Guided::target).doc("Without one it flies straight on");
        c.arg("side", &Guided::side).doc("If it has no owner");
        c.example({{"weapon", "proton_torpedo"}, {"at", {{"fwd_m", 100}}}, {"velocity", {{"fwd_mps", 200}}}}).see({"/missiles"});
        c.apply([](Context& x, const Guided& a) {
            const WeaponType* t = x.world.catalog->weapon(a.weapon);
            if (!t) return no_weapon(x.world, a.weapon);
            if (!t->flight) return fail("bad_argument", "This weapon does not fly by itself.", "weapon");
            Missile m;
            m.owner = a.owner;
            m.side = a.owner.id && x.world.get<Ship>(a.owner.id) ? x.world.get<Ship>(a.owner.id)->side : a.side;
            m.weapon = t->code;
            m.target = a.target;
            m.pos_m = a.at;
            m.velocity_mps = a.velocity;
            m.nose = normalized(rotate(a.face, Vec3{0, 0, -1}));
            m.fuel_s = t->flight->burn_s;
            m.hp = t->flight->hp;
            x.world.send_off(m);
            return ok({{"missile", x.world.missiles.back().id}});
        });
    }
    {
        auto c = r.add<Air>("weapon.set_air", K::Intent, "Sets how thick the air is. So far only missiles feel it: they lose speed, and their fins bite. For tests and scenarios.");
        c.arg("density", &Air::density).need().range(0, 5).doc("0: space. 1: at sea level");
        c.example({{"density", 0.3}}).see({"/missiles"});
        c.apply([](Context& x, const Air& a) { x.world.air = a.density; return ok(); });
    }
    {
        auto c = r.add<Rounds>("weapon.set_rounds", K::Edit, "Sets how full the guns and tubes of a ship are. For tests and scenarios.");
        c.arg("ship", &Rounds::ship).need().has("FireControl");
        c.arg("share", &Rounds::share).need().range(0, 1).doc("1 is full");
        c.example({{"ship", "/ships/red_1"}, {"share", 0.1}}).see({"/ships/<id>/weapons"});
        c.apply([](Context& x, const Rounds& a) {
            FireControl& f = x.tx->edit<FireControl>(a.ship.id);
            f.rounds = u32(std::lround(double(a.share) * f.rounds_max));
            for (const u64 p : x.world.children(a.ship.id)) if (x.world.get<Launcher>(p)) { Launcher& l = x.tx->edit<Launcher>(p); l.loaded = u32(std::lround(double(a.share) * l.most)); }
            return ok();
        });
    }
    {
        struct Fly { EntityRef ship; u32 count = 12; };
        auto c = r.add<Fly>("hangar.launch", K::Intent, "Sends small ships out of a hangar, one after the other. They fight for the side of their carrier.");
        c.arg("ship", &Fly::ship).need().has("Ship");
        c.arg("count", &Fly::count).range(1, 1000).doc("From each of its hangars");
        c.example({{"ship", "/ships/red_1"}, {"count", 12}}).raises({"hangar.launched", "hangar.lost"}).see({"/ships/<id>/hangars"});
        c.apply([](Context& x, const Fly& a) {
            u32 stored = 0;
            bool any = false;
            for (const u64 p : x.world.children(a.ship.id)) if (Hangar* h = x.world.find_part<Hangar>(p)) {
                any = true;
                h->recall = false;
                h->squads = 0;
                h->wanted = h->lost ? 0 : std::min(a.count, h->stored);
                stored += h->wanted;
                if (!x.dry_run) for (Wing& g : x.world.wings) if (g.hangar.id == p && g.task == WingTask::Home) g.task = WingTask::Hunt;
                if (!x.dry_run) for (const auto& [id, e] : x.world.ordered()) if (Berth* b = x.world.reg.try_get<Berth>(e); b && b->hangar.id == p) b->called = false;
            }
            if (!any) return x.dry_run ? ok() : fail("precondition_failed", "This ship has no hangar.", "ship");
            return ok({{"will_leave", stored}});
        });
    }
    {
        auto c = r.add<Whole>("hangar.recall", K::Intent, "Calls the small ships of a carrier home. They land and stay.");
        c.arg("ship", &Whole::ship).need().has("Ship");
        c.example({{"ship", "/ships/red_1"}}).raises({"hangar.caught", "hangar.landed"}).see({"/ships/<id>/hangars"});
        c.apply([](Context& x, const Whole& a) {
            bool any = false;
            for (const u64 p : x.world.children(a.ship.id)) if (Hangar* h = x.world.find_part<Hangar>(p)) { any = true; h->recall = true; h->wanted = 0; }
            return any || x.dry_run ? ok() : fail("precondition_failed", "This ship has no hangar.", "ship");
        });
    }
    {
        struct Doors { EntityRef ship; std::string order = "open", hangar; };
        auto c = r.add<Doors>("hangar.doors", K::Intent, "Opens or shuts the hangar doors of a ship and the hatches of its missile tubes, or leaves them to open by themselves when a craft wants through or a missile is to leave.");
        c.arg("ship", &Doors::ship).need().has("Ship");
        c.arg("order", &Doors::order).one_of({"auto", "open", "shut", "toggle"}).doc("toggle: open if it is not told to be open, else auto. Hatches of tubes always open to fire, so shut and auto are the same for them");
        c.arg("hangar", &Doors::hangar).doc("Only this one, a name in /ships/<id>/hangars or /ships/<id>/hatches; empty: all");
        c.example({{"ship", "/ships/red_1"}, {"order", "open"}}).raises({"hangar.opening", "hangar.closed", "tubes.opening", "tubes.shut"}).see({"/ships/<id>/hangars", "/ships/<id>/hatches"});
        c.apply([](Context& x, const Doors& a) {
            const auto type = x.world.catalog->ships.find(x.world.get<Ship>(a.ship.id)->type);
            u32 count = 0;
            for (const u64 p : x.world.children(a.ship.id)) if (TubeHatch* h = x.world.find_part<TubeHatch>(p)) {
                if (!a.hangar.empty() && x.world.get<Name>(p)->id != a.hangar) continue;
                ++count;
                if (x.dry_run) continue;
                h->held = a.order == "open" || (a.order == "toggle" && !h->held);
                h->idle_s = 1e3f;
            }
            for (const u64 p : x.world.children(a.ship.id)) if (Hangar* h = x.world.find_part<Hangar>(p)) {
                if (type == x.world.catalog->ships.end() || h->index >= type->second.hangars.size() || type->second.hangars[h->index].doors_s <= 0) continue;
                if (!a.hangar.empty() && x.world.get<Name>(p)->id != a.hangar) continue;
                ++count;
                if (x.dry_run) continue;
                h->order = a.order == "open" || (a.order == "toggle" && h->order != DoorOrder::Open) ? DoorOrder::Open : a.order == "shut" ? DoorOrder::Shut : DoorOrder::Auto;
                h->idle_s = 1e3f;
            }
            return count || x.dry_run ? ok({{"hangars", count}}) : fail("precondition_failed", "This ship has no hangar and no tubes with doors.", "ship");
        });
    }
    {
        auto c = r.add<Fire>("hangar.land", K::Intent, "Asks to land. The next hangar of the ship's side that it comes close to takes it in, repairs, fuels and arms it, and sends it out again.");
        c.arg("ship", &Fire::ship).need().has("Berth");
        c.arg("on", &Fire::on).doc("false: never mind");
        c.example({{"ship", "/ships/red_1"}}).raises({"hangar.caught", "hangar.landed", "hangar.launched"}).see({"/ships/<id>/Berth"});
        c.apply([](Context& x, const Fire& a) { x.world.find_part<Berth>(a.ship.id)->asked = a.on; return ok({{"asked", a.on}}); });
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
        auto c = r.add<Whole>("damage.repair", K::Edit, "Makes a ship whole again: hull, armour, shields, engines, guns, turrets and machines, with nothing broken off and no marks, and every gun, tube and tank full.");
        c.arg("ship", &Whole::ship).need().has("Ship");
        c.example({{"ship", "/ships/red_1"}}).raises({"engine.restored", "turret.restored"});
        c.apply([](Context& x, const Whole& a) {
            World& w = x.world;
            if (const Hull* h = w.get<Hull>(a.ship.id); h && h->from.id) return fail("precondition_failed", "This is a wreck. Repair the ship it broke off, or remove the wreck with ship.despawn.", "ship");
            make_whole(*x.tx, a.ship.id);
            rearm(*x.tx, a.ship.id);
            return ok();
        });
    }
}

}  // namespace ssg
