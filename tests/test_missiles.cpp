// Missiles and torpedoes, limited ammunition, hangars, and whom turrets go for first.
#include "access/loop.h"

#include "tests/shared.h"

#include <doctest/doctest.h>

using namespace ssg;

namespace {

struct Range {
    static Jobs& pool() { static Jobs j(4); return j; }
    World world{11};
    Access access;
    Loop loop{access};
    std::map<std::string, int> seen;  // events so far
    explicit Range(Jobs& jobs = pool()) : access(world, jobs) { world.catalog = ready_data(); for (const auto& e : access.reload_data().errors) FAIL_CHECK(e.message); }
    Json run(std::string cmd, Json args) {
        const Json r = access.run({{"cmd", cmd}, {"args", args}}, Caller::Test);
        REQUIRE_MESSAGE(r["ok"] == true, r.dump());
        return r["result"];
    }
    static Json place(DVec3 p, const char* unit = "_m") { return {{std::string("right") + unit, p.x}, {std::string("up") + unit, p.y}, {std::string("fwd") + unit, -p.z}}; }
    u64 ship(const std::string& type, const std::string& id, const char* side, DVec3 at, const char* stance = "none", float yaw = 0, DVec3 velocity = {}) {
        run("ship.spawn", {{"type", type}, {"id", id}, {"side", side}, {"stance", stance}, {"at", place(at)}, {"face", {{"yaw_deg", yaw}}}, {"velocity", place(velocity, "_mps")}});
        return world.id_of("/ships/" + id);
    }
    void ticks(int n) { for (int i = 0; i < n; ++i) { u64 last = access.events().empty() ? 0 : access.events().back().id; loop.tick_once(); for (const Event& e : access.events()) if (e.id > last) ++seen[e.type]; } }
    u64 missile(const char* weapon, DVec3 at, DVec3 velocity, u64 target, float yaw = 0) {
        Json a = {{"weapon", weapon}, {"at", place(at)}, {"velocity", place(velocity, "_mps")}, {"face", {{"yaw_deg", yaw}}}, {"side", "tests"}};
        if (target) a["target"] = world.path_of(target);
        return run("weapon.spawn_missile", a)["missile"];
    }
    u32 loaded(u64 id) { u32 n = 0; for (const u64 p : world.children(id)) if (const Launcher* l = world.get<Launcher>(p)) n += l->loaded; return n; }
    const Hangar* hangar(u64 id, int which = 0) { for (const u64 p : world.children(id)) if (const Hangar* h = world.get<Hangar>(p); h && which-- == 0) return h; return nullptr; }
};

}  // namespace

TEST_CASE("a torpedo finds a ship that flies steadily across") {
    for (const char* weapon : {"proton_torpedo", "concussion_missile", "fury_missile"}) for (const double far : {1500.0, 2500.0, 3500.0}) for (const double fast : {0.0, 200.0, 350.0}) {
        CAPTURE(std::string(weapon)); CAPTURE(far); CAPTURE(fast);
        Range f;
        const u64 t = f.ship("yt1300_falcon", "t", "b", {-600, 0, -far}, "none", 90, {fast, 0, 0});
        f.missile(weapon, {}, {0, 0, -200}, t);
        f.ticks(60 * 9);
        CHECK(f.seen["missile.hit"] == 1);
        CHECK(f.world.missiles.empty());
    }
}

TEST_CASE("missiles are as fast as real ones: Mach 2 to 4, within seconds") {
    for (const auto& [weapon, seconds] : {std::pair{"proton_torpedo", 5}, {"concussion_missile", 5}, {"fury_missile", 5}, {"heavy_torpedo", 10}, {"assault_missile", 6}, {"plasma_torpedo", 14}}) {
        CAPTURE(std::string(weapon));
        Range f;
        f.missile(weapon, {}, {}, 0);
        f.ticks(60 * seconds);
        REQUIRE(f.world.missiles.size() == 1);
        const double mach = length(f.world.missiles[0].velocity_mps) / 340;
        MESSAGE(std::string(weapon), ": Mach ", mach, " after ", seconds, " s");
        CHECK(mach > 2);
        CHECK(mach < 4.5);
    }
}

TEST_CASE("a fast missile overshoots who turns away late, cannot come back, and gives up") {
    Range f;
    const u64 t = f.ship("x_wing_t65b", "t", "b", {0, 0, -2600}, "none", 90, {250, 0, 0});
    f.run("helm.set_throttle", {{"ship", "/ships/t"}, {"value", 0.7}});
    f.missile("proton_torpedo", {}, {0, 0, -200}, t);
    double least = 1e9;
    int past = 0;
    for (int i = 0; i < 60 * 14 && !f.world.missiles.empty(); ++i) {
        const DVec3 d = f.world.get<Transform>(t)->pos_m - f.world.missiles[0].pos_m;
        const double far = length(d);
        if (far < 1500) f.run("helm.set_turn", {{"ship", "/ships/t"}, {"pitch", 1}});  // pulls up hard
        least = std::min(least, far);
        past += dot(d, f.world.missiles[0].velocity_mps) < 0;
        f.ticks(1);
    }
    MESSAGE("closest ", least, " m, flew on for ", past / 60.0, " s after passing");
    CHECK(f.seen["missile.hit"] == 0);
    CHECK(least > 3);
    CHECK(past > 60);
    CHECK(f.world.missiles.empty());
}

TEST_CASE("without fuel a missile goes straight on, and one without side jets needs its motor to turn") {
    Range f;
    f.missile("proton_torpedo", {}, {0, 0, -100}, 0);
    f.ticks(60 * 6);
    REQUIRE(f.world.missiles.size() == 1);
    CHECK(length(f.world.missiles[0].velocity_mps) > 600);
    // The tank is dry; a target off to the side no longer bends its path.
    f.world.missiles[0].fuel_s = 0;
    const u64 t = f.ship("yt1300_falcon", "t", "b", f.world.missiles[0].pos_m + DVec3{500, 0, -2000});
    f.world.missiles[0].target = {t};
    const DVec3 before = f.world.missiles[0].velocity_mps;
    f.ticks(120);
    REQUIRE(f.world.missiles.size() == 1);
    CHECK(length(f.world.missiles[0].velocity_mps - before) < 1e-6);
    // The great one turns far more slowly than the small one, and in a far wider bend.
    double turned[2]{};
    int i = 0;
    for (const char* weapon : {"concussion_missile", "plasma_torpedo"}) {
        Range g;
        const u64 aim = g.ship("cr90_corvette", "t", "b", {2600, 0, -3900});
        const WeaponType& w = *g.world.catalog->weapon(std::string(weapon));
        g.missile(weapon, {}, {0, 0, -double(w.speed_mps)}, aim);
        g.ticks(120);
        REQUIRE(g.world.missiles.size() == 1);
        const DVec3 v = g.world.missiles[0].velocity_mps;
        turned[i++] = std::atan2(v.x, -v.z) * 57.3;
    }
    MESSAGE("after 2 s: concussion missile ", turned[0], " deg, plasma torpedo ", turned[1], " deg");
    CHECK(turned[0] > 15);
    CHECK(turned[1] < 5);
}

TEST_CASE("air slows a missile that has burnt out") {
    double speed[2]{};
    for (int i = 0; i < 2; ++i) {
        Range f;
        f.run("weapon.set_air", {{"density", i}});
        f.missile("proton_torpedo", {}, {0, 0, -600}, 0);
        f.world.missiles[0].fuel_s = 0;
        f.ticks(240);
        REQUIRE(f.world.missiles.size() == 1);
        speed[i] = length(f.world.missiles[0].velocity_mps);
    }
    CHECK(speed[0] == doctest::Approx(600));
    CHECK(speed[1] < 480);
}

TEST_CASE("a fighter launches at a locked target; its gas and torpedoes run out, a freighter's guns do not") {
    Range f;
    const u64 x = f.ship("x_wing_t65b", "x", "a", {}), t = f.ship("cr90_corvette", "t", "b", {0, 0, -3000});
    CHECK(f.loaded(x) == 6);
    f.run("weapon.set_target", {{"ship", "/ships/x"}, {"target", "/ships/t"}});
    f.ticks(150);
    f.run("weapon.launch", {{"ship", "/ships/x"}, {"count", 2}});
    f.ticks(60);
    CHECK(f.loaded(x) == 4);
    REQUIRE(f.world.missiles.size() == 2);
    CHECK(f.world.missiles[0].target.id == t);
    f.ticks(60 * 9);
    CHECK(f.seen["missile.hit"] + f.seen["missile.shot_down"] == 2);
    CHECK(f.loaded(x) == 4);  // none grow back
    f.run("weapon.launch", {{"ship", "/ships/x"}, {"count", 9}});
    f.ticks(60 * 12);
    CHECK(f.loaded(x) == 0);
    CHECK(f.access.run({{"cmd", "weapon.launch"}, {"args", {{"ship", "/ships/x"}}}}, Caller::Test)["ok"] == false);

    f.run("weapon.set_rounds", {{"ship", "/ships/x"}, {"share", 0.01}});
    f.run("weapon.fire", {{"ship", "/ships/x"}});
    f.ticks(60 * 8);
    CHECK(f.world.get<FireControl>(x)->rounds == 0);
    const u32 shots = f.world.get<FireControl>(x)->shots;
    f.ticks(60);
    CHECK(f.world.get<FireControl>(x)->shots == shots);
    CHECK(f.seen["weapon.empty"] == 1);

    const u64 falcon = f.ship("yt1300_falcon", "f", "a", {0, 500, 0}), fury = f.ship("fury_interceptor", "g", "a", {0, 900, 0});
    CHECK(f.world.get<FireControl>(falcon)->rounds_max == 0);
    CHECK(f.world.get<FireControl>(fury)->rounds_max == 0);
    f.run("weapon.set_rounds", {{"ship", "/ships/f"}, {"share", 0}});
    f.ticks(60 * 60);
    CHECK(f.loaded(falcon) == 0);  // very slowly
    f.ticks(60 * 20);
    CHECK(f.loaded(falcon) == 2);
}

TEST_CASE("point defence stops a few torpedoes, a great salvo gets through") {
    double through[2];
    for (const int n : {3, 12}) {
        Range f;
        const u64 t = f.ship("mc_cruiser", "t", "b", {}, "none", 90);
        f.run("weapon.set_self_choose", {{"ship", "/ships/t"}, {"mode", "all"}});
        for (int i = 0; i < n; ++i) f.missile("heavy_torpedo", {(i - n / 2) * 120.0, 60.0 * (i % 3), 7000}, {0, 0, -300}, t);
        f.ticks(60 * 40);
        MESSAGE(n, " torpedoes: shot down ", f.seen["missile.shot_down"], ", hit ", f.seen["missile.hit"]);
        CHECK(f.seen["missile.shot_down"] >= 1);
        through[n > 3] = double(f.seen["missile.hit"]) / n;
    }
    CHECK(through[0] < 0.7);
    CHECK(through[1] > through[0]);
}

TEST_CASE("light guns go for fighters while heavy ones stay on the great ship") {
    Range f;
    const u64 s = f.ship("mc_cruiser", "s", "a", {}, "none", 90), d = f.ship("isd_imperial_1", "d", "b", {0, 0, -4000}, "none", 90);
    std::set<u64> ties;
    for (int i = 0; i < 8; ++i) ties.insert(f.ship("tie_ln", "t" + std::to_string(i), "b", {(i - 4) * 150.0, 300, -2000}));
    f.run("weapon.set_self_choose", {{"ship", "/ships/s"}, {"mode", "all"}});
    f.ticks(90);
    std::map<std::string, std::array<int, 2>> on;  // at the great ship, at fighters
    std::map<u64, int> each;
    for (const u64 p : f.world.children(s)) if (const Turret* t = f.world.get<Turret>(p); t && t->target.id) {
        if (t->target.id != d) ++each[t->target.id];
        if (rotate(f.world.get<Transform>(s)->rot, t->up).z < -0.1f) ++on[t->kind][t->target.id != d];  // of those whose deck looks towards the great ship
    }
    for (const auto& [kind, n] : on) MESSAGE(kind, ": ", n[0], " at the Star Destroyer, ", n[1], " at fighters");
    CHECK(on["defence"][1] > 0);
    CHECK(on["defence"][0] == 0);
    CHECK(on["light"][1] > 0);
    CHECK(on["heavy"][0] > 0);
    CHECK(on["heavy"][1] * 2 < on["heavy"][0]);  // only those with a bulge of the hull in the way
    CHECK(on["medium"][1] * 3 < on["medium"][0]);
    CHECK(each.size() >= 4);  // not all at the same one
}

TEST_CASE("a hangar sends out fighters, takes them back, and makes them ready again") {
    Range f;
    const u64 c = f.ship("mc_cruiser", "c", "a", {});
    REQUIRE(f.hangar(c));
    CHECK(f.hangar(c)->stored == 18);  // one of its two flight decks
    f.run("hangar.launch", {{"ship", "/ships/c"}, {"count", 2}});  // from each of its two decks
    f.ticks(60 * 14);
    CHECK(f.hangar(c)->stored + f.hangar(c, 1)->stored == 32);
    CHECK(f.hangar(c)->out + f.hangar(c, 1)->out == 4);
    CHECK(f.seen["collision.impact"] == 0);
    const u64 x = f.world.id_of("/ships/c_1");
    REQUIRE(x);
    CHECK(f.world.get<Ship>(x)->side == "a");
    CHECK(f.world.get<Pilot>(x)->stance == Stance::Hostile);

    // Out of gas and hurt: it goes home by itself and comes out whole.
    f.run("weapon.set_rounds", {{"ship", "/ships/c_1"}, {"share", 0}});
    f.world.find_part<Hull>(x)->structure *= 0.5f;
    f.ticks(60 * 60);
    CHECK(f.seen["hangar.landed"] == 1);
    f.ticks(60 * 60);
    REQUIRE(f.world.get<FireControl>(x));
    CHECK(f.world.get<FireControl>(x)->rounds == f.world.get<FireControl>(x)->rounds_max);
    CHECK(f.loaded(x) == 6);
    CHECK(f.world.get<Hull>(x)->structure == f.world.get<Hull>(x)->structure_max);
    CHECK(f.world.get<Berth>(x)->phase == BerthPhase::Out);

    f.run("hangar.recall", {{"ship", "/ships/c"}});
    f.ticks(60 * 120);
    CHECK(f.hangar(c)->stored == 18);  // one of its two flight decks
    CHECK(f.hangar(c)->out == 0);
    CHECK(f.seen["collision.impact"] == 0);
}

TEST_CASE("a hangar that is shot to pieces is lost with what is in it") {
    Range f;
    const u64 c = f.ship("isd_imperial_1", "c", "a", {});
    CHECK(f.hangar(c)->stored == 48);
    f.world.find_part<Zone>(f.world.id_of("/ships/c/zones/main_bay"))->structure = 0;
    f.ticks(2);
    CHECK(f.hangar(c)->lost);
    CHECK(f.hangar(c)->stored == 0);
    CHECK(f.seen["hangar.lost"] == 1);
}

TEST_CASE("a battle with missiles and hangars is the same after saving and with another number of workers") {
    auto play = [](Jobs& jobs, bool save) {
        Range f(jobs);
        f.ship("mc_cruiser", "home", "a", {0, 0, 2500}, "hostile");
        f.ship("isd_imperial_1", "foe", "b", {0, 100, -2500}, "hostile", 180);
        f.ship("fury_interceptor", "fury", "b", {300, 100, -1500}, "hostile", 180);
        f.ship("venator", "doors", "a", {1500, -200, 3000}, "hostile");  // its doors are on the move meanwhile
        f.ticks(60 * 14);
        CHECK(f.world.reg.view<Berth>().size() > 8);
        if (save) { World next(1); REQUIRE_FALSE(next.load_bytes(f.world.save_bytes())); CHECK(next.hash().total == f.world.hash().total); REQUIRE_FALSE(f.world.load(next.save())); }
        f.ticks(60 * 6);
        CHECK(f.seen["missile.launched"] > 0);
        return f.world.hash().total;
    };
    Jobs one(1), many(8);
    const u64 first = play(one, false);
    CHECK(play(many, false) == first);
    CHECK(play(many, true) == first);
}

TEST_CASE("the Victory opens the hatches on the side of its target, sends off missiles from there only, and shuts them again") {
    Range f;
    const u64 v = f.ship("vsd_victory_1", "v", "a", {}), t = f.ship("isd_imperial_1", "t", "b", {5000, 0, 0}, "none", 90);
    const ShipType& type = f.world.catalog->ships.at("vsd_victory_1");
    CHECK(type.zones.size() == 101);
    CHECK(type.turrets.size() == 50);
    REQUIRE(type.launchers.size() == 80);
    REQUIRE(type.tube_hatches.size() == 2);
    auto hatch = [&](const char* id) { return f.world.get<TubeHatch>(f.world.id_of(std::string("/ships/v/hatches/") + id))->open; };
    auto loaded = [&](float side) { u32 n = 0; for (const u64 p : f.world.children(v)) if (const Launcher* l = f.world.get<Launcher>(p); l && l->axis.x * side > 0) n += l->loaded; return n; };
    auto way = [&](DVec3 from, DVec3 to) { const auto hit = type.first(from, to, f.world.hull_state(f.world.find(v), type)); return hit ? type.zones[hit->zone].id : std::string("nothing"); };
    CHECK(loaded(1) == 40);
    CHECK(loaded(-1) == 40);
    const DVec3 above{290, 200, 210}, tubes{290, 8, 210};  // down through the upper leaf
    CHECK(way(above, tubes) == "hatch_upper_s");
    f.run("weapon.set_target", {{"ship", "/ships/v"}, {"target", "/ships/t"}});
    f.ticks(60 * 5);  // the seekers need a while
    CHECK(hatch("tubes_s") == 0);
    f.run("weapon.launch", {{"ship", "/ships/v"}, {"count", 8}});
    f.ticks(60 * 2);
    CHECK(hatch("tubes_s") > 0.3f);
    CHECK(f.seen["missile.launched"] == 0);  // not through shut hatches
    f.ticks(60 * 6);
    CHECK(f.seen["missile.launched"] == 8);
    CHECK(loaded(1) == 32);
    CHECK(loaded(-1) == 40);
    CHECK(hatch("tubes_p") == 0);
    CHECK(f.seen["tubes.opening"] == 1);
    for (const Missile& m : f.world.missiles) { CHECK(m.target.id == t); CHECK(m.velocity_mps.x > 0); }
    f.ticks(60 * 16);
    CHECK(f.seen["missile.hit"] == 8);
    CHECK(f.seen["tubes.shut"] == 1);
    CHECK(hatch("tubes_s") == 0);
    CHECK(f.world.get<Hull>(v)->structure == f.world.get<Hull>(v)->structure_max);  // none came back to its own ship

    // On command they stay open, and then the way in is free.
    f.run("hangar.doors", {{"ship", "/ships/v"}, {"hangar", "tubes_s"}, {"order", "open"}});
    f.ticks(60 * 12);
    CHECK(hatch("tubes_s") == 1);
    CHECK(hatch("tubes_p") == 0);
    CHECK(way({500, -2, 210}, {250, -2, 210}) != "hatch_upper_s");
    f.run("hangar.doors", {{"ship", "/ships/v"}, {"order", "shut"}});
    f.ticks(60 * 6);
    CHECK(hatch("tubes_s") == 0);
}

TEST_CASE("the missile of the Victory reaches 20 km and turns far tighter than the other great ones") {
    double turned[2]{};
    int i = 0;
    for (const char* weapon : {"assault_missile", "heavy_torpedo"}) {
        Range f;
        const u64 aim = f.ship("cr90_corvette", "t", "b", {9000, 0, 0});  // straight to the side
        f.missile(weapon, {}, {}, aim, 60);  // within what both seekers see
        f.world.missiles[0].velocity_mps = {0, 0, -900};  // and it flies ahead at full speed
        f.ticks(60 * 4);
        REQUIRE(f.world.missiles.size() == 1);
        const DVec3 v = f.world.missiles[0].velocity_mps;
        turned[i++] = std::atan2(v.x, -v.z) * 57.3;
    }
    MESSAGE("path bent after 4 s: assault missile ", turned[0], " deg, heavy torpedo ", turned[1], " deg");
    CHECK(turned[0] > 50);
    CHECK(turned[0] > 1.8 * turned[1]);
    Range f;
    const u64 t = f.ship("venator", "t", "b", {0, 0, -20000}, "none", 90, {100, 0, 0});
    f.missile("assault_missile", {}, {}, t);
    f.ticks(60 * 30);
    CHECK(f.seen["missile.hit"] == 1);
}

TEST_CASE("each side of the Victory fires from across the bow to almost straight behind, both sides ahead, and no missile touches its own ship") {
    struct Way { double turn, up; bool starboard, port; };
    for (const Way& one : {Way{0, 0, true, true}, {-25, 0, true, true}, {25, 0, true, true}, {45, 0, true, false}, {-45, 0, false, true}, {90, 0, true, false}, {-130, 0, false, true}, {165, 0, true, false}, {180, 0, false, false}, {0, 50, true, true}, {0, -50, true, true}, {-20, 25, true, true}}) {
        CAPTURE(one.turn); CAPTURE(one.up);
        Range f;
        const double a = one.turn / 57.29578, b = one.up / 57.29578;
        const u64 v = f.ship("vsd_victory_1", "v", "a", {});
        f.ship("isd_imperial_1", "t", "b", {9000 * std::sin(a) * std::cos(b), 9000 * std::sin(b), -9000 * std::cos(a) * std::cos(b)});
        const ShipType& type = f.world.catalog->ships.at("vsd_victory_1");
        f.run("weapon.set_target", {{"ship", "/ships/v"}, {"target", "/ships/t"}});
        f.ticks(60 * 5);
        f.run("weapon.launch", {{"ship", "/ships/v"}, {"count", 16}});
        auto left = [&](float side) { u32 n = 0; for (const u64 p : f.world.children(v)) if (const Launcher* l = f.world.get<Launcher>(p); l && l->axis.x * side > 0) n += l->loaded; return n; };
        std::map<u64, DVec3> was;
        int through = 0;
        for (int i = 0; i < 60 * 30; ++i) {
            f.ticks(1);
            const Transform& me = *f.world.get<Transform>(v);
            for (const Missile& m : f.world.missiles) {
                const DVec3 now = rotate(conjugate(to_double(me.rot)), m.pos_m - me.pos_m);
                if (const auto it = was.find(m.id); it != was.end() && m.age > 90) through += type.first(it->second, now, f.world.hull_state(f.world.find(v), type)).has_value();
                was[m.id] = now;
            }
        }
        const int sent = one.starboard || one.port ? 16 : 0;
        MESSAGE("turn ", one.turn, " up ", one.up, ": from starboard ", 40 - left(1), ", port ", 40 - left(-1), ", hit ", f.seen["missile.hit"], ", shot down ", f.seen["missile.shot_down"], ", through its own hull ", through);
        CHECK(40 - left(1) == (one.starboard ? one.port ? 8 : 16 : 0));
        CHECK(40 - left(-1) == (one.port ? one.starboard ? 8 : 16 : 0));
        CHECK(f.seen["missile.launched"] == sent);
        CHECK(f.seen["missile.hit"] + f.seen["missile.shot_down"] == sent);
        CHECK(through == 0);
        CHECK(f.world.get<Hull>(v)->structure == f.world.get<Hull>(v)->structure_max);
    }
}

TEST_CASE("missiles go round the bow of their own ship when it turns hard into them and the target is near") {
    for (const double turn : {-32.0, -26.0, 26.0, 32.0}) for (const double yaw : {-1.0, 1.0}) {
        CAPTURE(turn); CAPTURE(yaw);
        Range f;
        const u64 v = f.ship("vsd_victory_1", "v", "a", {});
        f.ship("cr90_corvette", "t", "b", {2200 * std::sin(turn / 57.29578), 0, -2200 * std::cos(turn / 57.29578)});
        const ShipType& type = f.world.catalog->ships.at("vsd_victory_1");
        f.run("weapon.set_target", {{"ship", "/ships/v"}, {"target", "/ships/t"}});
        f.ticks(60 * 4);
        f.run("helm.set_throttle", {{"ship", "/ships/v"}, {"value", 1}});
        f.run("helm.set_turn", {{"ship", "/ships/v"}, {"yaw", yaw}});
        f.run("weapon.launch", {{"ship", "/ships/v"}, {"count", 12}});
        std::map<u64, DVec3> was;
        int through = 0;
        for (int i = 0; i < 60 * 14; ++i) {
            f.ticks(1);
            const Transform& me = *f.world.get<Transform>(v);
            for (const Missile& m : f.world.missiles) {
                const DVec3 now = rotate(conjugate(to_double(me.rot)), m.pos_m - me.pos_m);
                if (const auto it = was.find(m.id); it != was.end() && m.age > 90) through += type.first(it->second, now, f.world.hull_state(f.world.find(v), type)).has_value();
                was[m.id] = now;
            }
        }
        CHECK(f.seen["missile.launched"] > 0);
        CHECK(through == 0);
    }
}

TEST_CASE("the captain of a Victory sends off both sides at a foe ahead, without turning a side to it") {
    Range f;
    const u64 v = f.ship("vsd_victory_1", "v", "a", {}, "hostile"), t = f.ship("isd_imperial_1", "t", "b", {0, 0, -9000}, "none", 180);
    double most = 0;  // how far off its bow the foe was while missiles left
    int last = 0, done = 0;
    for (int i = 0; i < 60 * 60; ++i) {
        f.ticks(1);
        if (f.seen["missile.launched"] == last) continue;
        last = f.seen["missile.launched"];
        done = i;
        const Transform& me = *f.world.get<Transform>(v);
        const DVec3 d = rotate(conjugate(to_double(me.rot)), normalized(f.world.get<Transform>(t)->pos_m - me.pos_m));
        most = std::max(most, std::acos(std::clamp(-d.z, -1.0, 1.0)) * 57.29578);
    }
    f.ticks(60 * 20);
    MESSAGE(last, " missiles sent off by ", done / 60, " s, foe at most ", most, " deg off the bow; ", f.seen["missile.hit"], " hit, ", f.loaded(v), " left");
    CHECK(last == 80);
    CHECK(most < 32);
    CHECK(f.seen["missile.hit"] >= 60);
    CHECK(f.world.get<Hull>(v)->structure > 0.5f * f.world.get<Hull>(v)->structure_max);
}
