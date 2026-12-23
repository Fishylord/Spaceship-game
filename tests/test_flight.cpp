// Movement, engines and the flight computer against hand-worked numbers.
#include "access/loop.h"
#include "access/replay.h"
#include "base/files.h"
#include "sim/allocator.h"

#include "tests/shared.h"

#include <doctest/doctest.h>

using namespace ssg;

namespace {

constexpr double kDeg = 180 / 3.14159265358979323846;

struct Flight {
    World world{1};
    Access access;
    Loop loop{access};
    u64 id{};
    explicit Flight(Jobs& jobs, const char* type = "x_wing_t65b") : access(world, jobs) {
        world.catalog = ready_data();
        const CatalogLoad load = access.reload_data();
        for (const auto& e : load.errors) FAIL_CHECK(e.message);
        run("ship.spawn", {{"type", type}, {"id", "a"}});
        id = world.id_of("/ships/a");
    }
    Json run(std::string cmd, Json args = Json::object()) {
        if (cmd.starts_with("helm.") || (cmd.starts_with("ship.set")) || cmd.starts_with("damage.")) if (!args.contains("ship")) args["ship"] = "/ships/a";
        Json r = access.run({{"cmd", cmd}, {"args", args}}, Caller::Test);
        REQUIRE_MESSAGE(r["ok"] == true, r.dump());
        return r["result"];
    }
    void ticks(int n) { for (int i = 0; i < n; ++i) loop.tick_once(); }
    double view(const char* path) { return run("query.get", {{"paths", std::string("/ships/a/") + path}})["rows"][0]["value"]; }
    const RigidBody& body() { return *world.get<RigidBody>(id); }
    const Transform& place() { return *world.get<Transform>(id); }
};

Jobs& pool() {
    static Jobs j(12);
    return j;
}

double roll(u32& n) { return random_unit(7, 1, Stream::Test, 0, n++); }

// The best answer by brute force: accelerated projected gradient, run until it stops moving.
double cost_of(const std::vector<Actuator>& list, const std::array<double, 6>& d, const std::vector<double>& u) {
    double c = 0;
    for (size_t i = 0; i < list.size(); ++i) c += std::pow(list[i].cost * u[i], 2);
    for (size_t r = 0; r < 6; ++r) {
        double got = -d[r];
        for (size_t i = 0; i < list.size(); ++i) got += list[i].effect[r] * u[i];
        c += kTrackWeight * std::pow(kRowWeight[r] * got, 2);
    }
    return c;
}

}  // namespace

TEST_CASE("every ship file loads, and the X-wing weighs and balances as designed") {
    const CatalogLoad load = load_catalog(project_root() / "data", Catalog{});
    for (const auto& e : load.errors) FAIL_CHECK(e.message);
    CHECK(load.catalog->ships.size() == 10);
    const ShipType& x = load.catalog->ships.at("x_wing_t65b");
    CHECK(x.engines.size() == 4 + 24);
    const Mass m = x.mass_with(x.fuel_kg);
    CHECK(m.mass_kg == doctest::Approx(10'000));
    CHECK(length(m.com_m) < 0.02);
    MESSAGE("X-wing inertia, pitch yaw roll: ", m.i_pitch_kgm2, " ", m.i_yaw_kgm2, " ", m.i_roll_kgm2);
    for (const auto& e : x.engines) if (e.thruster && e.id.find("_s") != std::string::npos) MESSAGE(e.id, " ", e.force_max_n / 1000, " kN");
    CHECK(std::abs(m.i_pitch_yaw_kgm2) < 1);   // left and right halves are equal
    CHECK(std::abs(m.i_yaw_roll_kgm2) < 0.02 * m.i_yaw_kgm2);
    CHECK(x.mass_with(0).mass_kg == doctest::Approx(9'000));
}

TEST_CASE("mistakes in a ship file are named by rule, file and field") {
    auto texts = read_catalog_texts(project_root() / "data");
    const Catalog good = *build_catalog(texts, Catalog{}).catalog;
    auto problem = [&](const std::string& from, const std::string& to) {
        auto t = texts;
        std::string& s = t["ships/x_wing_t65b/ship.json"];
        const size_t at = s.find(from);
        REQUIRE(at != std::string::npos);
        s.replace(at, from.size(), to);
        const CatalogLoad r = build_catalog(t, good);
        CHECK(r.catalog->ships.at("x_wing_t65b").mass_kg == 10'000);  // the old ship stays
        return r.errors.empty() ? std::string() : r.errors[0].message;
    };
    CHECK(has_text(problem("\"format_version\": 1,", "\"format_version\": 1"), "E001"));
    std::string e = problem("\"spool_s\"", "\"spool_ms\"");
    CHECK(has_text(e, "E002"));
    CHECK(has_text(e, "handling.spool_s"));
    e = problem("\"right_m\": 1.15, \"up_m\": 0.7", "\"right_m\": 11.5, \"up_m\": 0.7");
    CHECK(has_text(e, "E104"));
    CHECK(has_text(e, "engines.engine.at.right_m = 11.5"));
    CHECK(has_text(problem("\"use\": \"rcs_body\"", "\"use\": \"rcs_boddy\""), "E102"));
    CHECK(has_text(problem("\"nose\": 0.23", "\"nose\": 0.53"), "E103"));
    CHECK(has_text(problem("\"nozzles\": [\"up\", \"down\", \"right\", \"left\"]", "\"nozzles\": [\"up\", \"down\"]"), "E108"));  // nothing left to slide sideways with
}

TEST_CASE("the thrust solver finds the best answer") {
    u32 n = 0;
    double worst = 0;
    int most_steps = 0;
    for (int problem = 0; problem < 400; ++problem) {
        std::vector<Actuator> list(size_t(6 + roll(n) * 20));
        for (auto& a : list) {
            for (auto& e : a.effect) e = roll(n) * 2 - 1;
            a.low = roll(n) < 0.3 ? -1 : 0;
            a.high = roll(n) < 0.1 ? a.low : 1;
            a.cost = 0.5 + roll(n) * 3;
        }
        ActiveSet set;
        std::vector<double> u(list.size());
        for (int demand = 0; demand < 25; ++demand) {  // each starts from the last answer, as in flight
            std::array<double, 6> d;
            for (auto& x : d) x = (roll(n) * 2 - 1) * 3;
            const int steps = allocate(list, d, set, u, 200);
            most_steps = std::max(most_steps, steps);
            // At the best point no actuator can move to lower the cost: the slope is zero, or points out of its limits.
            std::array<double, 6> miss{};
            for (size_t r = 0; r < 6; ++r) { miss[r] = -d[r]; for (size_t i = 0; i < list.size(); ++i) miss[r] += list[i].effect[r] * u[i]; }
            const double cost = cost_of(list, d, u);
            for (size_t i = 0; i < list.size(); ++i) {
                REQUIRE(u[i] >= list[i].low);
                REQUIRE(u[i] <= list[i].high);
                double slope = 2 * list[i].cost * list[i].cost * u[i];
                for (size_t r = 0; r < 6; ++r) slope += 2 * kTrackWeight * kRowWeight[r] * kRowWeight[r] * miss[r] * list[i].effect[r];
                // Convexity: moving this one actuator anywhere in its range gains at most this much.
                const double gain = std::max(0.0, -slope * ((slope < 0 ? list[i].high : list[i].low) - u[i]));
                worst = std::max(worst, gain / std::max(cost, 1.0));
            }
        }
    }
    CHECK(worst < 1e-6);
    MESSAGE("10,000 demands: worst gap ", worst, ", most steps ", most_steps);
}

TEST_CASE("a free spin keeps its energy and momentum, and a middle axis spin flips over") {
    Flight f(pool());
    const SymMat3 inertia = f.world.get<Mass>(f.id)->inertia();
    auto energy = [&] { const DVec3 w = to_double(f.body().turn_rate_radps); return 0.5 * dot(w, inertia * w); };
    auto momentum = [&] { return rotate(normalized(to_double(f.place().rot)), inertia * to_double(f.body().turn_rate_radps)); };
    f.run("ship.set_kinematics", {{"pitch_dps", 70}, {"yaw_dps", 60}, {"roll_dps", 60}});
    const double e0 = energy();
    const DVec3 l0 = momentum();
    double worst_e = 0, worst_l = 0;
    for (int i = 0; i < 3600; ++i) {
        f.ticks(1);
        worst_e = std::max(worst_e, std::abs(energy() / e0 - 1));
        worst_l = std::max(worst_l, length(momentum() - l0) / length(l0));
    }
    MESSAGE("60 s of tumbling: energy error ", worst_e, ", momentum drift ", worst_l);
    CHECK(worst_e < 1e-4);
    CHECK(worst_l < 1e-3);

    // Pitch is the axis in the middle: smaller than yaw, larger than roll.
    CHECK(inertia.zz < inertia.xx);
    CHECK(inertia.xx < inertia.yy);
    f.run("ship.set_kinematics", {{"pitch_dps", 100}, {"yaw_dps", 1}, {"roll_dps", 1}});
    bool flipped = false;
    for (int i = 0; i < 3600; ++i) { f.ticks(1); flipped |= f.body().turn_rate_radps.x * kDeg < -80; }
    CHECK(flipped);
}

TEST_CASE("the X-wing flies as its handling table says") {
    Flight f(pool());
    // Full throttle: 60 m/s2 once the engines have spun up, 400 m/s after 6.7 s, and no drift off the line.
    f.run("helm.set_throttle", {{"value", 1}});
    f.ticks(60);
    const double v1 = length(f.body().velocity_mps);
    f.ticks(60);
    CHECK(length(f.body().velocity_mps) - v1 == doctest::Approx(60).epsilon(0.02));
    f.ticks(120 + 360 + 300);
    CHECK(f.view("motion/speed_mps") == doctest::Approx(400).epsilon(0.005));
    CHECK(f.body().turn_rate_radps.x * kDeg < 0.01);

    // Stop from the limit: 13.3 s and 2,707 m with reverse thrust.
    const double from = f.place().pos_m.z;
    f.run("helm.stop");
    int t = 0;
    while (f.body().velocity_mps.z < -4 && t < 2000) { f.ticks(1); ++t; }
    const double stop_s = t / 60.0, stop_m = from - f.place().pos_m.z;
    MESSAGE("stop from 400 m/s: ", stop_s, " s, ", stop_m, " m");
    CHECK(stop_s == doctest::Approx(13.3).epsilon(0.05));
    CHECK(stop_m == doctest::Approx(2707).epsilon(0.05));
    f.ticks(300);
    CHECK(length(f.body().velocity_mps) < 0.1);

    // From rest the engines sit wider than they are tall, so it yaws better than it pitches. Running engines add to both.
    // A held stick reaches at least that within its build-up plus 0.5 s, and never passes the highest allowed rate by more than 3%.
    CHECK(f.view("turning/yaw/rate_dps") > 1.2 * f.view("turning/pitch/rate_dps"));
    for (const auto& [stick, axis, rate] : {std::tuple{"pitch", 0, 90.0}, std::tuple{"yaw", 1, 90.0}, std::tuple{"roll", 2, 150.0}}) {
        CAPTURE(stick);
        const double rest = f.view((std::string("turning/") + stick + "/rate_dps").c_str());
        f.run("helm.set_turn", {{stick, 1}});
        int reached = 0;
        double top = 0;
        for (int i = 1; i <= 150; ++i) {
            f.ticks(1);
            const Vec3 w = f.body().turn_rate_radps;
            const double now = (axis == 0 ? w.x : axis == 1 ? -w.y : -w.z) * kDeg;
            if (!reached && now >= 0.9 * rest) reached = i;
            top = std::max(top, now);
        }
        MESSAGE(stick, ": 90% after ", reached / 60.0, " s, top ", top);
        CHECK(reached / 60.0 <= (axis == 2 ? 1.1 : 1.0) * (0.9 + 0.5));
        CHECK(reached > 0);
        CHECK(top < rate * 1.03);
        CHECK(top > rest * 0.98);
        f.run("helm.set_turn", {{stick, 0}});
        f.ticks(120);
    }

    // Sideways, up and down each push as hard as the table says.
    for (const auto& [args, expected] : {std::pair{Json{{"right", 1}, {"up", 0}}, 30.0}, std::pair{Json{{"right", 0}, {"up", 1}}, 120.0}, std::pair{Json{{"right", 0}, {"up", -1}}, 30.0}}) {
        f.run("helm.set_assist", {{"translation", false}});
        f.run("helm.set_translation", args);
        f.ticks(30);
        const DVec3 a = f.body().velocity_mps;
        f.ticks(60);
        CHECK(length(f.body().velocity_mps - a) == doctest::Approx(expected).epsilon(0.02));
        f.run("helm.stop");
        f.ticks(400);
    }

    // Half a turn round to a direction behind: 2.4 s in the table.
    f.run("helm.stop");
    f.ticks(600);
    f.run("helm.set_bank_mode", {{"mode", "flat"}});
    const Vec3 up = rotate(f.place().rot, {0, 1, 0}), back = rotate(f.place().rot, {0, 0, 1});
    const Vec3 goal = normalized(back + up * 0.01f);
    f.run("helm.face", {{"direction", {{"right", goal.x}, {"up", goal.y}, {"fwd", -goal.z}}}});
    int arrive = 0;
    double past = 0;
    for (int i = 1; i <= 400; ++i) {
        f.ticks(1);
        const double angle = std::acos(std::clamp(double(dot(rotate(f.place().rot, {0, 0, -1}), goal)), -1.0, 1.0)) * kDeg;
        if (!arrive && angle < 3) arrive = i;
        if (arrive && i > arrive + 60) past = std::max(past, angle);
    }
    MESSAGE("half a turn, to within 3 degrees: ", arrive / 60.0, " s");
    CHECK(arrive > 0);
    CHECK(arrive / 60.0 < 4);
    CHECK(past < 1);
}

TEST_CASE("a lost engine turns the ship with rotation assist off, and only slows it with assist on") {
    // Upper starboard engine gone: the port side pushes the nose right, and the lower pair pushes it up.
    Flight f(pool());
    f.run("helm.set_throttle", {{"value", 1}});
    f.ticks(60);
    f.run("helm.set_gimbal_lock", {{"locked", true}});
    f.ticks(30);
    f.run("helm.set_assist", {{"rotation", false}});
    f.run("damage.set_component", {{"component", "engine_s_d"}, {"health_frac", 0}});
    f.ticks(6);  // the thrusters let go
    const Vec3 a = f.body().turn_rate_radps;
    f.ticks(6);
    const Vec3 b = f.body().turn_rate_radps;
    const SymMat3 inertia = f.world.get<Mass>(f.id)->inertia();
    const double yaw = -(b.y - a.y) / 0.1, pitch = (b.x - a.x) / 0.1;
    MESSAGE("one engine out, no assist: yaw ", yaw, " rad/s2, pitch ", pitch, " rad/s2");
    CHECK(yaw == doctest::Approx(150e3 * 1.15 / inertia.yy).epsilon(0.05));
    CHECK(pitch == doctest::Approx(150e3 * 0.7 / inertia.xx).epsilon(0.05));

    Flight g(pool());
    g.run("helm.set_throttle", {{"value", 1}});
    g.ticks(60);
    g.run("damage.set_component", {{"component", "engine_s_d"}, {"health_frac", 0}});
    g.ticks(30);
    const double v = length(g.body().velocity_mps);
    double drift = 0;
    for (int i = 0; i < 180; ++i) { g.ticks(1); drift = std::max(drift, std::acos(std::min(1.0, -double(rotate(g.place().rot, {0, 0, -1}).z))) * kDeg); }
    const double accel = (length(g.body().velocity_mps) - v) / 3;
    MESSAGE("one engine out, assist on: ", accel, " m/s2, nose moved ", drift, " degrees");
    CHECK(accel == doctest::Approx(45).epsilon(0.05));
    CHECK(drift < 1);
    CHECK(g.world.get<FlightComputer>(g.id)->short_of_force);
}

TEST_CASE("a tap nudges, holding builds up to a full turn, and each ship builds up at its own speed") {
    auto turned = [](Flight& f) { const Vec3 n = rotate(f.place().rot, {0, 0, -1}); return std::atan2(n.x, -n.z) * kDeg; };
    Flight f(pool());
    f.run("helm.set_turn", {{"yaw", 1}});
    f.ticks(6);  // a tenth of a second
    f.run("helm.set_turn", {{"yaw", 0}});
    f.ticks(60);
    MESSAGE("X-wing, a 0.1 s tap: ", turned(f), " degrees");
    CHECK(turned(f) > 0.1);
    CHECK(turned(f) < 2);

    std::string steps;
    double last = 0, biggest = 0;
    f.run("helm.set_turn", {{"yaw", 1}});
    for (int i = 1; i <= 8; ++i) {
        f.ticks(12);
        const double now = f.view("motion/yaw_dps");
        steps += std::format("{:.0f} ", now);
        CHECK(now > last - 2);
        biggest = std::max(biggest, now - last);
        last = now;
    }
    MESSAGE("X-wing turn rate every 0.2 s while held: ", steps, "degrees/s");
    CHECK(biggest < 35);  // no jump
    CHECK(last > 80);

    Flight d(pool(), "isd_imperial_1");
    d.run("helm.set_turn", {{"yaw", 1}});
    d.ticks(96);  // the same 1.6 s
    MESSAGE("Star Destroyer after the same 1.6 s: ", d.view("motion/yaw_dps"), " of ", d.view("turning/yaw/rate_dps"), " degrees/s");
    CHECK(d.view("motion/yaw_dps") < 0.2 * d.view("turning/yaw/rate_dps"));
}

TEST_CASE("the nose settles on the aim point quickly and without swinging past") {
    for (const double angle : {1.0, 10.0, 45.0}) {
        Flight f(pool());
        f.run("helm.face", {{"direction", {{"right", std::sin(angle / kDeg)}, {"fwd", std::cos(angle / kDeg)}}}});
        int there = 0;
        double furthest = 0;
        for (int i = 1; i <= 240; ++i) {
            f.ticks(1);
            const Vec3 n = rotate(f.place().rot, {0, 0, -1});
            const double now = std::atan2(n.x, -n.z) * kDeg;
            furthest = std::max(furthest, now);
            if (!there && now > angle * 0.9) there = i;
        }
        MESSAGE("aim ", angle, " degrees away: 90% there after ", there / 60.0, " s, furthest ", furthest);
        CHECK(there > 0);
        CHECK(there / 60.0 < 1.0 + angle / 45);
        CHECK(furthest < angle * 1.03 + 0.02);
    }
}

TEST_CASE("push over mass decides how a ship speeds up and stops") {
    // The same X-wing at twice the mass, with the same engines, gets half of both.
    auto texts = read_catalog_texts(project_root() / "data");
    std::string& ship = texts.at("ships/x_wing_t65b/ship.json");
    const std::string from = "\"total_kg\": 10000";
    REQUIRE(ship.find(from) != std::string::npos);
    ship.replace(ship.find(from), from.size(), "\"total_kg\": 20000");
    const CatalogLoad heavy = build_catalog(texts, Catalog{});
    REQUIRE(heavy.errors.empty());
    CHECK(heavy.catalog->ships.at("x_wing_t65b").handling->fwd_mps2 == doctest::Approx(30).epsilon(0.001));
    CHECK(heavy.catalog->ships.at("x_wing_t65b").handling->rev_mps2 == doctest::Approx(15).epsilon(0.001));
}

TEST_CASE("where the engines sit decides how a ship turns") {
    // A Star Destroyer's engines sit in one wide row: pushing with one side and pulling with the other yaws it, but nothing
    // sits above or below to pitch it. Only swung nozzles pitch it, and those need running engines.
    Flight f(pool(), "isd_imperial_1");
    MESSAGE("Star Destroyer at rest: ", f.run("query.get", {{"paths", "/ships/a/turning"}})["rows"][0]["value"].dump());
    CHECK(f.view("turning/yaw/from_thrust_dps2") > 10 * f.view("turning/pitch/from_thrust_dps2"));
    CHECK(f.view("turning/yaw/rate_dps") > 2 * f.view("turning/pitch/rate_dps"));
    CHECK(f.view("turning/pitch/from_swing_dps2") == 0);

    // Turning on the spot, the engines on one side pull while the others push, and the ship stays where it is.
    f.run("helm.set_turn", {{"yaw", 1}});
    f.ticks(5 * 60);
    CHECK(f.view("engines/main_outer_s/Engine/output_frac") < -0.01);  // turning right: starboard pulls
    CHECK(f.view("engines/main_outer_p/Engine/output_frac") > 0.01);
    f.ticks(15 * 60);
    const double yaw = f.view("motion/yaw_dps");
    MESSAGE("Star Destroyer turning on the spot: ", yaw, " degrees/s, drifted ", length(f.place().pos_m), " m");
    CHECK(yaw > 0.9 * f.view("turning/yaw/rate_dps"));
    CHECK(length(f.place().pos_m) < 50);
    f.run("helm.stop");
    f.ticks(40 * 60);
    CHECK(std::abs(f.view("motion/yaw_dps")) < 0.1);

    f.run("helm.set_throttle", {{"value", 1}});
    f.ticks(8 * 60);
    MESSAGE("under full push: ", f.run("query.get", {{"paths", "/ships/a/turning"}})["rows"][0]["value"].dump());
    CHECK(f.view("turning/pitch/from_swing_dps2") > 0);

    // Losing an outer engine costs turning; losing all engines leaves only the small thrusters and gyros.
    Flight x(pool());
    const double whole = x.view("turning/yaw/rate_dps");
    x.run("damage.set_component", {{"component", "engine_s_d"}, {"health_frac", 0}});
    const double three = x.view("turning/yaw/rate_dps");
    x.run("damage.set_component", {{"component", "engines"}, {"health_frac", 0}});
    const double none = x.view("turning/yaw/rate_dps");
    MESSAGE("X-wing yaw rate with 4, 3 and 0 engines: ", whole, ", ", three, ", ", none);
    CHECK(three < 0.75 * whole);
    CHECK(none < 0.3 * whole);
}

TEST_CASE("a strafe never rolls the ship, and a turn at speed banks it into the turn") {
    Flight f(pool());
    f.run("helm.set_translation", {{"right", -1}});
    f.ticks(180);
    f.run("helm.set_translation", {{"right", 0}});
    f.ticks(120);
    CHECK(std::abs(f.view("motion/face/roll_deg")) < 0.5);
    CHECK(std::abs(f.place().pos_m.y) < 0.1);
    f.run("helm.set_throttle", {{"value", 0.6}});
    f.ticks(500);
    f.run("helm.face", {{"direction", {{"right", 0.2}, {"fwd", 1}}}});  // 11 degrees: a correction, not a turn
    f.ticks(240);
    CHECK(std::abs(f.view("motion/face/roll_deg")) < 3);
    f.run("helm.face", {{"direction", {{"right", 1}, {"fwd", 1}}}});
    f.ticks(45);
    const double bank = f.view("motion/face/roll_deg");
    MESSAGE("bank in a hard right turn: ", bank, " degrees");
    CHECK(bank > 10);  // right wing down
    CHECK(bank < 100);
    f.ticks(400);
    CHECK(f.view("motion/turn_rate_dps") < 0.5);  // settles, and does not keep rolling
}

TEST_CASE("drift, throttle hold and fuel") {
    Flight f(pool());
    f.run("helm.set_throttle", {{"value", 0.75}});
    f.ticks(900);
    CHECK(f.view("motion/speed_mps") == doctest::Approx(300).epsilon(0.005));
    const DVec3 before = normalized(f.body().velocity_mps);
    f.run("helm.set_assist", {{"translation", false}});
    f.run("helm.set_throttle", {{"value", 0}});
    f.run("helm.face", {{"direction", {{"right", 1}, {"up", 0}, {"fwd", 0}}}});
    f.ticks(300);
    CHECK(rotate(f.place().rot, {0, 0, -1}).x > 0.999);
    CHECK(std::acos(std::min(1.0, dot(before, normalized(f.body().velocity_mps)))) * kDeg < 1);

    Flight g(pool());
    g.run("helm.set_assist", {{"translation", false}, {"limiter", false}});
    g.run("helm.set_throttle", {{"value", 1}});
    g.run("ship.set_fuel", {{"fuel_frac", 0.02}});  // 20 kg is 36 s
    int t = 0;
    while (g.world.get<Fuel>(g.id)->mass_kg > 0 && t < 4000) { g.ticks(1); ++t; }
    CHECK(t / 60.0 == doctest::Approx(36).epsilon(0.01));
    CHECK(g.world.get<Mass>(g.id)->mass_kg < 9'012);
    g.ticks(5);
    const double v = length(g.body().velocity_mps);
    g.run("helm.set_turn", {{"yaw", 1}});
    g.ticks(120);
    CHECK(length(g.body().velocity_mps) == doctest::Approx(v));
    CHECK(g.body().turn_rate_radps.y * kDeg < -4);  // the gyros still turn it, slowly
}

TEST_CASE("a capital ship moves without shaking, far from the origin and with a fighter beside it") {
    for (const double far_m : {3e5, 1.5e11}) {  // 300 km, and as far as the Sun
        Flight f(pool(), "isd_imperial_1");
        f.run("ship.set_kinematics", {{"at", {{"right_m", far_m}}}, {"velocity", {{"fwd_mps", 120}}}, {"yaw_dps", 1.5}});
        f.run("ship.spawn", {{"type", "x_wing_t65b"}, {"id", "b"}, {"at", {{"right_m", far_m}, {"up_m", 400}, {"fwd_m", -300}}}, {"velocity", {{"fwd_mps", 120}}}});
        const DVec3 com = to_double(f.world.get<Mass>(f.id)->com_m);
        auto centre = [&] { return f.place().pos_m + rotate(normalized(to_double(f.place().rot)), com); };
        const DVec3 start = centre();
        double noise = 0;
        bool near = false;
        for (int i = 1; i <= 36'000 / (far_m > 1e6 ? 10 : 1); ++i) {
            f.ticks(1);
            near |= f.world.near_groups().first > 0;
            const DVec3 off = centre() - start - DVec3{0, 0, -120.0 * i / 60};
            noise = std::max(noise, length(off));
        }
        CHECK(near);  // Jolt was handed both ships
        MESSAGE("Star Destroyer at ", far_m, " m: position noise ", noise, " m");
        CHECK(noise < 0.01);
    }
}

TEST_CASE("a fighter at full speed never passes through a moving corvette") {
    int hits = 0, through = 0;
    u32 n = 0;
    Flight f(pool(), "cr90_corvette");
    const auto& type = f.world.catalog->ships.at("cr90_corvette");
    const ZoneBox* box = &type.zones[0];
    for (const auto& z : type.zones) if (length(z.high - z.low) > length(box->high - box->low)) box = &z;
    const Vec3 middle = (box->low + box->high) * 0.5f;
    for (int i = 0; i < 200; ++i) {
        const double a = roll(n) * 6.283, b = std::asin(roll(n) * 2 - 1);
        const DVec3 dir{std::cos(b) * std::cos(a), std::sin(b), std::cos(b) * std::sin(a)};
        const DVec3 from = to_double(middle) - dir * 200.0, v = dir * 420.0 + DVec3{0, 0, -250};
        f.run("ship.set_kinematics", {{"at", {{"up_m", 0}}}, {"face", {{"yaw_deg", 0}}}, {"velocity", {{"fwd_mps", 250}}}, {"pitch_dps", 0}, {"yaw_dps", 0}, {"roll_dps", 0}});
        f.run("ship.spawn", {{"type", "x_wing_t65b"}, {"id", "b"}, {"at", {{"right_m", from.x}, {"up_m", from.y}, {"fwd_m", -from.z}}}, {"velocity", {{"right_mps", v.x}, {"up_mps", v.y}, {"fwd_mps", -v.z}}}});
        const u64 fighter = f.world.id_of("/ships/b");
        bool hit = false;
        for (int t = 0; t < 45 && !hit; ++t) {
            f.ticks(1);
            const DVec3 slower = f.world.get<RigidBody>(fighter)->velocity_mps - v;
            hit = length(slower) > 1;
        }
        hits += hit;
        through += !hit;
        f.run("ship.despawn", {{"ship", "/ships/b"}});
    }
    CHECK(hits == 200);
    CHECK(through == 0);
    const Json found = f.run("event.find", {{"types", "collision.impact"}, {"limit", 1000}});
    CHECK(found["events"].size() >= 200);
}

TEST_CASE("collisions give the same result with 1 and 12 workers") {
    auto run = [](Jobs& jobs) {
        Flight f(jobs, "cr90_corvette");
        for (int i = 0; i < 24; ++i) {
            const std::string id = std::format("x_{}", i);
            f.run("ship.spawn", {{"type", "x_wing_t65b"}, {"id", id}, {"at", {{"right_m", 60 + 14 * (i % 6)}, {"up_m", 6 * (i / 6) - 9}, {"fwd_m", i}}}, {"velocity", {{"right_mps", -50 - i}}}});
            f.run("helm.set_throttle", {{"ship", "/ships/" + id}, {"value", 0.1 * (i % 5)}});
        }
        std::vector<StateHash> h;
        for (int i = 0; i < 300; ++i) { f.ticks(1); if (i % 10 == 0) h.push_back(f.world.hash()); }
        return h;
    };
    Jobs one(1);
    CHECK(compare(run(one), run(pool())) == "");
}

TEST_CASE("cost of a tick") {
    Flight f(pool());
    for (int i = 0; i < 99; ++i) {
        const std::string id = std::format("x_{}", i);
        f.run("ship.spawn", {{"type", "x_wing_t65b"}, {"id", id}, {"at", {{"right_m", 100 + 100 * i}}}});
        f.run("helm.set_throttle", {{"ship", "/ships/" + id}, {"value", 0.5}});
        f.run("helm.set_turn", {{"ship", "/ships/" + id}, {"pitch", 0.01 * i}});
    }
    const double start = seconds_since_start();
    f.ticks(300);
    MESSAGE("100 X-wings turning: ", (seconds_since_start() - start) / 300 * 1000, " ms a tick");
}
