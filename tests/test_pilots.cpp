// Teams, turrets that choose for themselves, ship classes, and ships that fly themselves.
#include "access/loop.h"
#include "base/files.h"
#include "engine/battles.h"

#include "tests/shared.h"

#include <doctest/doctest.h>

using namespace ssg;

namespace {

struct Fight {
    static Jobs& pool() { static Jobs j(6); return j; }
    World world{7};
    Access access;
    Loop loop{access};
    explicit Fight(Jobs& jobs = pool()) : access(world, jobs) { world.catalog = ready_data(); for (const auto& e : access.reload_data().errors) FAIL_CHECK(e.message); }
    Json run(std::string cmd, Json args) {
        const Json r = access.run({{"cmd", cmd}, {"args", args}}, Caller::Test);
        REQUIRE_MESSAGE(r["ok"] == true, r.dump());
        return r["result"];
    }
    u64 ship(const std::string& type, const std::string& id, const char* side, DVec3 at, const char* stance = "none", float yaw = 0) {
        run("ship.spawn", {{"type", type}, {"id", id}, {"side", side}, {"stance", stance}, {"at", {{"right_m", at.x}, {"up_m", at.y}, {"fwd_m", -at.z}}}, {"face", {{"yaw_deg", yaw}}}});
        return world.id_of("/ships/" + id);
    }
    void ticks(int n) { for (int i = 0; i < n; ++i) loop.tick_once(); }
    DVec3 at(u64 id) { return world.get<Transform>(id)->pos_m; }
    double apart(u64 a, u64 b) { return length(at(a) - at(b)); }
    const Hull& hull(u64 id) { return *world.get<Hull>(id); }
    const Pilot& pilot(u64 id) { return *world.get<Pilot>(id); }
    template <class F> int turrets(u64 ship, F f) { int n = 0; for (const u64 p : world.children(ship)) if (const Turret* t = world.get<Turret>(p)) n += f(*t); return n; }
};

}  // namespace

TEST_CASE("every ship can be flown, and turns and speeds up about as its file says") {
    for (const auto& [name, type] : ready_data()->ships) {
        CAPTURE(name);
        CHECK_FALSE(type.ship_class.empty());
        REQUIRE(type.handling);
        Fight f;
        const u64 s = f.ship(name, "s", "a", {});
        const Handling h = *f.world.get<Handling>(s);
        f.run("helm.set_throttle", {{"ship", "/ships/s"}, {"value", 1}});
        f.ticks(int(60 * std::min(40.f, 1.3f * h.speed_limit_mps / h.fwd_mps2 + 4 * h.spool_s)));
        const double speed = length(f.world.get<RigidBody>(s)->velocity_mps);
        f.run("helm.set_turn", {{"ship", "/ships/s"}, {"yaw", 1}});
        float most = 0;
        for (int i = 0; i < 60 * int(std::min(30.f, 2 + h.turn_build_s + 2 * h.time_to_turn_s)); ++i) { f.ticks(1); most = std::max(most, std::abs(f.world.get<RigidBody>(s)->turn_rate_radps.y) / kRadPerDeg); }
        MESSAGE(name, ": ", speed, " of ", h.speed_limit_mps, " m/s, yaw ", most, " of ", h.yaw_dps, " deg/s, best bearing ", type.best_bearing_deg, ", guns reach ", type.gun_range_m);
        CHECK(speed > 0.9 * h.speed_limit_mps);
        CHECK(most > 0.55f * h.yaw_dps);
    }
}

TEST_CASE("idle turrets look after themselves while the pilot aims the others, or all of them do") {
    Fight f;
    const u64 s = f.ship("isd_imperial_1", "d", "empire", {}), left = f.ship("cr90_corvette", "left", "rebel", {-4000, 300, 0}), right = f.ship("cr90_corvette", "right", "rebel", {4000, 300, 0});
    auto count = [&](u64 on) { return f.turrets(s, [&](const Turret& t) { return t.target.id == on; }); };
    // The pilot looks at the one to starboard, with every weapon chosen.
    f.run("weapon.aim", {{"ship", "/ships/d"}, {"point", {{"right_m", 4000}, {"up_m", 300}}}});
    f.ticks(60);
    CHECK(count(left) == 0);
    f.run("weapon.set_self_choose", {{"ship", "/ships/d"}, {"mode", "idle"}});
    f.ticks(300);
    const int idle = count(left);
    const u32 shots = f.world.get<FireControl>(s)->shots;
    CHECK(idle > 30);           // those that cannot see past the ship's own hull
    CHECK(count(right) < 5);    // the others wait for the trigger
    CHECK(shots > 0);
    f.run("weapon.set_self_choose", {{"ship", "/ships/d"}});  // the next one: all
    CHECK(f.world.get<FireControl>(s)->self_choose == SelfChoose::All);
    f.ticks(120);
    CHECK(count(left) > 30);
    CHECK(count(right) > 30);
    f.run("weapon.set_self_choose", {{"ship", "/ships/d"}});
    CHECK(f.world.get<FireControl>(s)->self_choose == SelfChoose::Off);
    f.ticks(2);
    CHECK(count(left) + count(right) == 0);
}

TEST_CASE("turrets never choose their own team, and hold their fire while one of it is in the way") {
    Fight f;
    const u64 s = f.ship("isd_imperial_1", "d", "empire", {}), mate = f.ship("isd_imperial_1", "mate", "empire", {2200, 0, 0}), foe = f.ship("cr90_corvette", "foe", "rebel", {5200, 0, 0});
    f.run("weapon.set_self_choose", {{"ship", "/ships/d"}, {"mode", "all"}});
    const float whole = f.hull(mate).structure;
    f.ticks(480);
    CHECK(f.turrets(s, [&](const Turret& t) { return t.target.id == mate; }) == 0);
    CHECK(f.turrets(s, [&](const Turret& t) { return t.target.id == foe; }) > 20);
    CHECK(f.hull(mate).structure == whole);
    CHECK(f.world.get<Shield>(mate)->port == doctest::Approx(f.world.get<Shield>(mate)->most(2)));
    // Change sides, and the nearer one is the target.
    f.run("ship.set_side", {{"ship", "/ships/mate"}, {"side", "rebel"}});
    f.ticks(120);
    CHECK(f.turrets(s, [&](const Turret& t) { return t.target.id == mate; }) > 20);
}

TEST_CASE("a fighter hurts a great ship far more than another fighter, and heavy guns gain nothing") {
    // The same hits on bare hulls, fired by ships of two classes.
    auto harm = [](const char* shooter, const char* target, const char* weapon, DVec3 from, DVec3 v) {
        Fight f;
        f.ship(shooter, "a", "a", {0, 20000, 0});
        const u64 t = f.ship(target, "t", "b", {});
        if (Shield* s = f.world.find_part<Shield>(t)) for (u32 i = 0; i < 6; ++i) s->*Shield::kEnergy[i] = 0;
        const float before = f.hull(t).structure;
        for (int i = 0; i < 20; ++i) { f.run("weapon.spawn_projectile", {{"weapon", weapon}, {"owner", "/ships/a"}, {"at", {{"right_m", from.x}, {"up_m", from.y}, {"fwd_m", -from.z}}}, {"velocity", {{"right_mps", v.x}, {"up_mps", v.y}, {"fwd_mps", -v.z}}}}); f.ticks(1); }
        f.ticks(20);
        return before - f.hull(t).structure;
    };
    const float small = harm("x_wing_t65b", "isd_imperial_1", "fighter_laser", {150, 300, 200}, {0, -1500, 0}), none = harm("isd_imperial_1", "isd_imperial_1", "fighter_laser", {150, 300, 200}, {0, -1500, 0});
    MESSAGE("20 bolts on a Star Destroyer: ", small, " from an X-wing, ", none, " without its class");
    CHECK(small > 20 * std::max(1.f, none));
    CHECK(small == doctest::Approx(20 * 6 * 8 * 0.5).epsilon(0.35));
    const float duel = harm("x_wing_t65b", "tie_ln", "fighter_laser", {0, 30, 0}, {0, -1500, 0}), same = harm("isd_imperial_1", "tie_ln", "fighter_laser", {0, 30, 0}, {0, -1500, 0});
    CHECK(duel == doctest::Approx(same));
}

TEST_CASE("hostile ships attack, neutral ones only answer, passive ones run and shoot back") {
    {
        Fight f;  // neutral: nothing happens until it is hit
        const u64 a = f.ship("tie_ln", "a", "empire", {}, "neutral"), b = f.ship("x_wing_t65b", "b", "rebel", {0, 0, -1500}, "neutral");
        f.ticks(600);
        CHECK(f.world.get<FireControl>(a)->shots + f.world.get<FireControl>(b)->shots == 0);
        CHECK(f.pilot(a).foe.id == 0);
        const DVec3 at = f.at(a);
        f.run("weapon.spawn_projectile", {{"weapon", "fighter_laser"}, {"owner", "/ships/b"}, {"at", {{"right_m", at.x}, {"up_m", at.y + 40}, {"fwd_m", -at.z}}}, {"velocity", {{"up_mps", -1500}}}});
        f.ticks(30);
        CHECK(f.pilot(a).foe.id == b);
        f.ticks(900);
        CHECK(f.world.get<FireControl>(a)->shots > 0);
    }
    {
        Fight f;  // hostile: finds the enemy, and only the enemy
        const u64 a = f.ship("x_wing_t65b", "a", "rebel", {}, "hostile"), mate = f.ship("x_wing_t65b", "mate", "rebel", {80, 0, 0}), foe = f.ship("tie_ln", "foe", "empire", {500, 200, -6000}, "none", 90);
        f.run("helm.set_throttle", {{"ship", "/ships/foe"}, {"value", 0.4}});
        int took = 0;
        while (took < 60 * 60 && !f.hull(foe).destroyed) { f.ticks(1); ++took; }
        MESSAGE("a lone TIE flying straight on is gone after ", took / 60.0, " s, ", f.world.get<FireControl>(a)->hits, " hits of ", f.world.get<FireControl>(a)->shots, " shots");
        CHECK(f.hull(foe).destroyed);
        CHECK_FALSE(f.hull(mate).destroyed);
        CHECK_FALSE(f.hull(a).destroyed);
    }
    {
        Fight f;  // passive: gets away from someone who hunts, and fires at whoever hits it
        const u64 run = f.ship("cr90_corvette", "run", "rebel", {}, "passive"), hunter = f.ship("tie_ln", "hunter", "empire", {0, 100, 2500}, "hostile");
        f.ticks(30);
        CHECK(f.pilot(run).doing == Doing::Fleeing);
        CHECK(f.world.get<FireControl>(run)->shots == 0);
        const DVec3 before = f.at(run);
        f.ticks(60 * 40);
        CHECK(f.at(run).z < before.z - 1500);
        CHECK(f.world.get<FireControl>(run)->shots > 0);
        CHECK(f.pilot(hunter).foe.id == run);
    }
}

TEST_CASE("the player takes the controls from a pilot and gives them back") {
    Fight f;
    const u64 a = f.ship("x_wing_t65b", "a", "rebel", {}, "hostile"), b = f.ship("tie_ln", "b", "empire", {0, 0, -4000});
    f.ticks(60);
    CHECK(f.pilot(a).foe.id == b);
    f.run("pilot.set_manned", {{"ship", "/ships/a"}, {"on", true}});
    f.run("helm.set_throttle", {{"ship", "/ships/a"}, {"value", 0.2}});
    f.ticks(120);
    CHECK(f.world.get<Helm>(a)->throttle == 0.2f);
    f.run("pilot.set_manned", {{"ship", "/ships/a"}, {"on", false}});
    f.ticks(30);
    CHECK(f.world.get<Helm>(a)->throttle > 0.9f);
}

TEST_CASE("a battle between two fleets: ships of every size fight, nobody rams a great ship, and it repeats exactly") {
    auto battle = [](Jobs& jobs, int seconds, bool look) {
        Fight f(jobs);
        f.ship("isd_imperial_1", "isd", "empire", {0, 0, -7000}, "hostile", 180);
        f.ship("lunar_cruiser", "lunar", "rebel", {0, 0, 7000}, "hostile");
        f.ship("sword_frigate", "sword", "rebel", {2500, 200, 6000}, "hostile");
        f.ship("cr90_corvette", "cr90", "rebel", {-1500, 0, 4500}, "hostile");
        f.ship("yt1300_falcon", "falcon", "rebel", {-900, 100, 4500}, "hostile");
        f.ship("fury_interceptor", "fury", "empire", {800, 100, -4500}, "hostile", 180);
        for (int i = 0; i < 6; ++i) { f.ship("x_wing_t65b", std::format("x{}", i), "rebel", {i * 60.0 - 150, 100, 4000}, "hostile"); f.ship("tie_ln", std::format("t{}", i), "empire", {i * 60.0 - 150, 100, -4000}, "hostile", 180); }
        const u64 seen = f.access.events().empty() ? 0 : f.access.events().back().id;
        f.ticks(60 * seconds);
        if (look) {
            int lost = 0, rammed = 0;
            std::string who;
            std::set<std::string> gone;
            std::map<std::string, u64> last;
            for (const Event& e : f.access.events()) {
                if (e.id <= seen) continue;
                if (e.type == "ship.destroyed") { ++lost; gone.insert(e.subject); }
                if (e.type != "collision.impact" || e.data.value("speed_mps", 0.0) < 60) continue;
                const std::string other = e.data.value("with", "");  // one touch may last a few ticks. Pieces and dead ships may fly into anything
                if (other.find("wreck") != std::string::npos || e.subject.find("wreck") != std::string::npos || gone.contains(other) || gone.contains(e.subject)) continue;
                for (const char* great : {"/ships/isd", "/ships/lunar", "/ships/sword"}) if ((e.subject == great || other == great) && (!last.contains(e.subject + other) || e.tick > last[e.subject + other] + 60)) { ++rammed; who += std::format("\n{} {} with {}", e.tick, e.subject, other); }
                last[e.subject + other] = e.tick;
            }
            for (const auto& [path, id] : f.world.paths()) if (const FireControl* c = f.world.get<FireControl>(id)) { const Hull& h = f.hull(id); who += std::format("\n{} {} shots {} hits, hull {:.0f}%{}", path, c->shots, c->hits, 100 * h.structure / h.structure_max, h.destroyed ? " lost" : ""); if (const Berth* b = f.world.get<Berth>(id); !b || !b->home.id) CHECK_MESSAGE((c->shots > 0 || h.destroyed), path); }  // some fighters have only just left their hangar
            MESSAGE(lost, " lost, ", rammed, " bumps of living ships into great ones", who);
            CHECK(lost > 2);
            CHECK(rammed <= 2);
        }
        return f.world.hash().total;
    };
    battle(Fight::pool(), 50, true);
    Jobs one(1);
    CHECK(battle(one, 12, false) == battle(Fight::pool(), 12, false));
}

TEST_CASE("pilots never go for wrecks or for ships that are lost") {
    Fight f;
    for (int i = 0; i < 10; ++i) { f.ship("x_wing_t65b", std::format("x{}", i), "rebel", {i * 60.0, 100, 2000}, "hostile"); f.ship("yt1300_falcon", std::format("t{}", i), "empire", {i * 60.0, 100, -2000}, "hostile", 180); }
    int pieces = 0, wrong = 0, steering = 0;
    for (int t = 0; t < 60 * 40; ++t) {
        f.ticks(1);
        if (t % 20 != 19) continue;  // a pilot looks again every 15 ticks
        for (const auto& [path, id] : f.world.paths()) {
            const Hull* h = f.world.get<Hull>(id);
            if (!h) continue;
            pieces += h->from.id != 0;
            const Pilot* p = f.world.get<Pilot>(id);
            if (!p) continue;
            if (h->destroyed) { const Helm* helm = f.world.get<Helm>(id); steering += helm && helm->engaged; continue; }
            const Hull* foe = p->foe.id ? f.world.get<Hull>(p->foe.id) : nullptr;
            wrong += foe && foe->from.id;
        }
    }
    CHECK(pieces > 0);
    CHECK(wrong == 0);
    CHECK(steering < 5);  // only in the very tick in which they were lost
}

TEST_CASE("the battle screen has words for everything a pilot can do") {
    const auto& names = component_of<Pilot>().type.find("doing")->names;
    REQUIRE(names.size() == size_t(Doing::Searching) + 1);
    for (size_t i = 0; i < names.size(); ++i) { CAPTURE(names[i]); CHECK(std::string_view(doing_text(Doing(i))) != ""); }
}

TEST_CASE("the battle screen puts ships on their own side, with room between them") {
    std::vector<Battles::Spot> all;
    for (int team = 0; team < 4; ++team)
        for (const auto& [count, radius] : {std::pair{3u, 800.f}, {24u, 8.f}, {2u, 80.f}}) {
            const auto spots = Battles::places(all, team, count, radius, 6000);
            REQUIRE(spots.size() == count);
            const double yaw = Battles::heading(team) * kRadPerDeg;
            for (const DVec3& p : spots) {
                CHECK(std::sin(yaw) * p.x - std::cos(yaw) * p.z <= -2999);        // behind its own line, and looking at the middle
                for (const auto& s : all) CHECK(length(s.at - p) > s.radius + radius);
                all.push_back({p, radius});
            }
        }
}

TEST_CASE("every scene builds in one step, and its ships start clear of each other") {
    for (const auto& file : std::filesystem::directory_iterator(project_root() / "data/scenes")) {
        if (file.path().extension() != ".json") continue;
        CAPTURE(file.path().filename().string());
        const Json scene = Json::parse(read_text(file.path()).value());
        CHECK_FALSE(scene.value("title", "").empty());
        Fight f;
        const auto [edits, orders] = Battles::sort_out(scene, f.access.commands);
        CHECK(edits.size() + orders.size() == scene["commands"].size());
        f.run("cmd.batch", {{"items", edits}});
        for (const Json& o : orders) f.run(o["cmd"], o["args"]);
        std::vector<Battles::Spot> all;
        for (const Json& e : edits) {
            const float r = ready_data()->ships.at(e["args"]["type"].get<std::string>()).radius_m;
            const DVec3 p = f.at(f.world.id_of("/ships/" + e["args"]["id"].get<std::string>()));
            for (const auto& s : all) CHECK(length(s.at - p) > std::max(s.radius, r));
            all.push_back({p, r});
        }
    }
}

TEST_CASE("a great ship fights great ships and leaves fighters to its turrets") {
    Fight f;
    const u64 home = f.ship("mc_cruiser", "home", "rebel", {}, "hostile"), destroyer = f.ship("isd_imperial_1", "destroyer", "empire", {0, 0, -7000}, "hostile", 180);
    for (int i = 0; i < 4; ++i) f.ship("tie_ln", "tie_" + std::to_string(i), "empire", {-200.0 + 130 * i, 300, -1500}, "hostile", 180);
    f.ticks(60 * 8);
    CHECK(f.pilot(home).foe.id == destroyer);
    CHECK(f.turrets(home, [&](const Turret& t) { return t.target.id && t.target.id != destroyer; }) > 5);
}

TEST_CASE("a captain turns a beaten side away and never shows the engines") {
    Fight f;
    const u64 me = f.ship("mc_cruiser", "me", "rebel", {}, "hostile"), foe = f.ship("isd_imperial_1", "foe", "empire", {0, 0, -5000}, "none", 90);
    f.run("weapon.set_self_choose", {{"ship", "/ships/foe"}, {"mode", "off"}});
    auto bearing = [&](u64 of, u64 to) { const Transform& t = *f.world.get<Transform>(of); const DVec3 d = rotate(conjugate(normalized(to_double(t.rot))), normalized(f.at(to) - t.pos_m)); return std::pair{std::atan2(d.x, -d.z) * 57.29578, d.z}; };
    double astern = -1;
    auto wait = [&](int seconds) { for (int i = 0; i < seconds * 60; ++i) { if (i % 600 == 0) f.run("damage.repair", {{"ship", "/ships/foe"}}); f.ticks(1); astern = std::max(astern, bearing(me, foe).second); } };
    auto wreck = [&](auto in) { for (const u64 p : f.world.children(me)) if (const Zone* z = f.world.get<Zone>(p); z && in(*z)) { Zone& hit = *f.world.find_part<Zone>(p); hit.structure *= 0.1f; hit.armour_mm = 0; } };
    Shield& s = *f.world.find_part<Shield>(me);
    wait(30);
    const double fresh = bearing(me, foe).first;
    wreck([](const Zone& z) { return z.high.z < -200; });  // the bow
    s.fore = 0;
    wait(60);
    const double first = bearing(me, foe).first;
    CHECK(std::abs(first) > 45);
    CHECK(std::abs(first) < 115);
    const float side = first > 0 ? 1.f : -1.f;  // now the side it shows; the other is as new
    wreck([&](const Zone& z) { return (z.low.x + z.high.x) * side > 40 && z.high.z >= -200; });
    s.port = s.starboard = 0;
    (side > 0 ? s.port : s.starboard) = s.most(2);
    wait(110);
    const double then = bearing(me, foe).first;
    MESSAGE("the foe was at ", fresh, " degrees, at ", first, " after the bow was wrecked, and at ", then, " after that side was; furthest astern ", astern);
    CHECK(then * first < 0);
    CHECK(std::abs(then) > 30);
    CHECK(astern < 0.55);          // never more than 33 degrees behind the beam, also while turning
}
