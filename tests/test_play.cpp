// What sits between the player and the simulation, without a graphics card: the smooth clock, guessing ahead, and keys.
#include "access/loop.h"
#include "base/files.h"
#include "engine/input.h"
#include "engine/viewer.h"

#include "tests/shared.h"

#include <doctest/doctest.h>

using namespace ssg;

TEST_CASE("three buffers hand over the newest state and never mix two") {
    TripleBuffer<std::array<u64, 64>> b;
    std::atomic<bool> done{false};
    std::thread writer([&] {
        for (u64 i = 1; i <= 200'000; ++i) { b.back().fill(i); b.publish(); }
        done = true;
    });
    u64 last = 0;
    bool whole = true, forwards = true;
    while (!done || b.take()) {
        b.take();
        const auto& a = b.front();
        for (const u64 v : a) whole &= v == a[0];
        forwards &= a[0] >= last;
        last = a[0];
    }
    writer.join();
    b.take();
    CHECK(whole);
    CHECK(forwards);
    CHECK(b.front()[0] == 200'000);
}

TEST_CASE("the smooth clock moves evenly at 144 pictures a second, slows down exactly, and stands still when paused") {
    for (const double speed : {1.0, 0.25, 4.0}) {
        CAPTURE(speed);
        SceneFeed::Clock c;
        double now = 0, before = 0, worst = 0;
        for (int i = 0; i < 1500; ++i) {
            now += 1.0 / 144;
            const double tick_s = 1.0 / 60 / speed, made = std::floor(now / tick_s) * tick_s;  // newest state, made exactly on time
            c.advance(1.0 / 144, now, std::floor(now / tick_s) / 60, made, speed, false);
            if (i > 300) worst = std::max(worst, std::abs(c.at - before - speed / 144));
            before = c.at;
        }
        CHECK(worst < speed / 144 * 0.1);
        CHECK(std::abs(c.at - now * speed) < 1.6 / 60 * std::max(1.0, speed));
        const double held = std::floor(now * 60 * speed) / 60;
        for (int i = 0; i < 100; ++i) c.advance(1.0 / 144, now += 1.0 / 144, held, now, speed, true);
        const double stopped = c.at;
        for (int i = 0; i < 100; ++i) c.advance(1.0 / 144, now += 1.0 / 144, held, now, speed, true);
        CHECK(c.at == doctest::Approx(stopped).epsilon(1e-6));
    }
}

TEST_CASE("guessing ahead follows a turning ship") {
    SceneShip s;
    s.velocity = {0, 0, -100};
    s.spin_radps = {0, 1, 0};
    s.com_m = {0, 0, 2};
    const Pose p = guess_ahead(s, 0.02);
    const DVec3 com = p.pos + rotate(to_double(p.rot), DVec3{0, 0, 2});
    CHECK(com.z == doctest::Approx(0));  // 2 m behind the origin, minus 100 m/s for 0.02 s
    CHECK(com.x == doctest::Approx(0));
    CHECK(forward_of(p.rot).x == doctest::Approx(-std::sin(0.02)).epsilon(1e-4));
}

TEST_CASE("in the ship viewer the mouse turns the ship, the wheel moves closer and a click picks the part under it") {
    static Jobs jobs(4);
    World world{1};
    Access access(world, jobs);
    world.catalog = ready_data();
    access.reload_data();
    Loop loop(access);
    SceneFeed feed(access);
    Viewer viewer(access, feed);
    access.open_host();
    double now = seconds_since_start();
    auto frames = [&](int n) { for (int i = 0; i < n; ++i) { access.pump_host(); feed.begin_frame(now += 1.0 / 60); viewer.ship(now); viewer.publish(); access.pump(); loop.tick_once(); } };
    auto run = [&](const char* cmd, Json args) {
        Json out;
        access.submit({{"cmd", cmd}, {"args", std::move(args)}}, Caller::Test, [&](Json r) { out = std::move(r); });
        for (int i = 0; i < 20 && out.is_null(); ++i) frames(1);
        return out;
    };
    auto shown = [&] { frames(2); return run("query.get", {{"paths", "/viewer"}})["result"]["rows"][0]["value"]; };
    frames(3);
    CHECK(run("viewer.open", {{"ship", "isd_imperial"}})["error"]["did_you_mean"][0] == "isd_imperial_1");
    for (const auto& [id, type] : world.catalog->ships) {  // every ship: from every side the middle of the picture shows a part, or a gap
        REQUIRE(run("viewer.open", {{"ship", id}})["ok"] == true);
        const Json v = shown();
        CHECK(v["name"].get<std::string>() == type.name);
        CHECK(!v["parts"].empty());
        CHECK(!v["facts"].empty());
    }
    REQUIRE(viewer.on);
    REQUIRE(run("viewer.open", {{"ship", "isd_imperial_1"}})["ok"] == true);
    REQUIRE(run("viewer.look", {{"az_deg", 0}, {"el_deg", 89}, {"distance", 1}})["ok"] == true);  // straight down on the turrets ahead of the terraces
    frames(5);
    auto event = [&](InputEvent::Kind kind, float x, float y, bool down = false) { viewer.feed({kind, now, 0, x, y, down}, 1600, 900); };
    event(InputEvent::MousePlace, 800, 450);
    event(InputEvent::Button, 0, 0, true);
    event(InputEvent::Button, 0, 0, false);
    const Json picked = shown();
    MESSAGE("from above, the middle is ", picked["part"].dump(), ", ", picked["about"].dump());
    CHECK(picked["part"] == "medium_05");
    CHECK(viewer.label()->text == picked["about_title"].get<std::string>());
    const View before = viewer.view();
    event(InputEvent::Button, 0, 0, true);
    event(InputEvent::MousePlace, 700, 380);
    event(InputEvent::Button, 0, 0, false);
    const View turned = viewer.view();
    CHECK(length(turned.pos - before.pos) > 100);
    CHECK(shown()["part"] == "medium_05");  // a drag picks nothing
    event(InputEvent::Wheel, 0, 3);
    frames(60);
    CHECK(length(viewer.view().pos) < length(turned.pos) * 0.8);
    // What it colours and what it lists are the same parts.
    std::vector<PartBox> rows;
    u32 zones = 0, turrets = 0;
    viewer.table(rows, zones, turrets);
    const ShipType& type = world.catalog->ships.at("isd_imperial_1");
    CHECK(turrets - zones == type.zones.size());
    CHECK(rows.size() - turrets == type.turrets.size());
    REQUIRE(run("viewer.close", Json::object())["ok"] == true);
    CHECK(!viewer.on);
    CHECK(shown()["open"] == false);
}

TEST_CASE("keys fly the ship") {
    static Jobs jobs(4);
    World world{1};
    Access access(world, jobs);
    world.catalog = ready_data();
    access.reload_data();
    Loop loop(access);
    SceneFeed feed(access);
    Camera camera(access, feed);
    Input input(access, feed, camera);
    access.open_host();
    REQUIRE(access.run({{"cmd", "ship.spawn"}, {"args", {{"type", "x_wing_t65b"}, {"id", "a"}}}}, Caller::Test)["ok"] == true);
    const u64 id = world.id_of("/ships/a");
    double now = seconds_since_start();
    auto frames = [&](int n) { for (int i = 0; i < n; ++i) { access.pump_host(); feed.begin_frame(now += 1.0 / 60); input.update(1.0 / 60); access.pump(); loop.tick_once(); } };
    auto key = [&](int code, bool down) { input.feed({InputEvent::Key, seconds_since_start(), code, 0, 0, down}); };
    frames(3);
    CHECK(input.ship == "/ships/a");
    // Shift changes the set speed slowly at first and faster while held.
    constexpr int kShift = 0xA0, kCtrl = 0xA2;
    key(kShift, true);
    frames(6);
    const float tap = input.throttle();
    CHECK(tap > 0.01f);
    CHECK(tap < 0.04f);
    float before = tap, step = 0;
    for (int i = 0; i < 3; ++i) {
        frames(18);
        CHECK(input.throttle() - before > step);
        step = input.throttle() - before;
        before = input.throttle();
    }
    key(kShift, false);
    frames(60);
    CHECK(world.get<Helm>(id)->throttle > 0.2f);  // and it stays after letting go
    CHECK(world.get<Helm>(id)->throttle == doctest::Approx(input.throttle()));
    key(0x27, true);  // the right arrow slides
    frames(5);
    CHECK(world.get<Helm>(id)->right == 1);
    input.lose_focus();  // switching to another window lets go of everything
    frames(5);
    CHECK(world.get<Helm>(id)->right == 0);

    input.feed({InputEvent::MouseMove, seconds_since_start(), 0, 200, 0, false});  // 200 counts right is 10 degrees
    frames(120);
    const Vec3 nose = forward_of(world.get<Transform>(id)->rot);
    CHECK(std::atan2(nose.x, -nose.z) * 57.29578f == doctest::Approx(10).epsilon(0.05));

    key('B', true);
    frames(3);
    CHECK(!world.get<Helm>(id)->assist_translation);
    CHECK(world.get<Helm>(id)->throttle == 0);
    key('B', false);
    frames(3);
    CHECK(world.get<Helm>(id)->assist_translation);
    CHECK(world.get<Helm>(id)->throttle > 0.2f);  // back to the setting from before the drift

    // D turns with the engines, and letting go stops the turn where the nose is.
    key('D', true);
    frames(60);
    CHECK(world.get<Helm>(id)->yaw == 1);
    CHECK(world.get<RigidBody>(id)->turn_rate_radps.y < -0.8f);
    key('D', false);
    const Vec3 at = forward_of(world.get<Transform>(id)->rot);
    frames(90);
    CHECK(world.get<Helm>(id)->yaw == 0);
    CHECK(std::abs(world.get<RigidBody>(id)->turn_rate_radps.y) < 0.02f);
    const Vec3 end = forward_of(world.get<Transform>(id)->rot);
    const float on = std::asin(std::clamp(cross(end, at).y, -1.f, 1.f)) * 57.29578f;  // carried on to the right
    MESSAGE("after letting go of D the nose carries on for ", on, " degrees");
    CHECK(on > 0);
    CHECK(on < 25);

    // W lifts the nose and S lowers it, and letting go stops the turn.
    auto climb = [&] { return std::asin(forward_of(world.get<Transform>(id)->rot).y) * 57.29578f; };
    const float level = climb();
    key('W', true);
    frames(40);
    CHECK(world.get<Helm>(id)->pitch == 1);
    key('W', false);
    frames(90);
    const float raised = climb();
    CHECK(raised > level + 8);
    CHECK(world.get<Helm>(id)->pitch == 0);
    CHECK(length(world.get<RigidBody>(id)->turn_rate_radps) < 0.02f);
    key('S', true);
    frames(40);
    key('S', false);
    frames(90);
    CHECK(climb() < raised - 8);

    // Ctrl slows down, waits at zero, then goes into reverse. The turn keys keep their direction there.
    key(kCtrl, true);
    int at_zero = 0;
    for (int i = 0; i < 240; ++i) { frames(1); at_zero += input.throttle() == 0; }
    key(kCtrl, false);
    CHECK(at_zero >= 20);
    CHECK(at_zero <= 30);
    CHECK(input.throttle() == -1);
    frames(300);
    CHECK(world.get<Helm>(id)->throttle == -1);
    const DVec3 back = rotate(conjugate(to_double(world.get<Transform>(id)->rot)), world.get<RigidBody>(id)->velocity_mps);
    CHECK(back.z > 60);
    key('D', true);
    frames(60);
    CHECK(world.get<RigidBody>(id)->turn_rate_radps.y < -0.8f);
    key('D', false);
    frames(90);
    key('W', true);
    frames(60);
    CHECK(world.get<RigidBody>(id)->turn_rate_radps.x > 0.8f);
    key('W', false);
    frames(90);

    // The wheel moves the view closer and farther, between limits, and leaves the speed alone.
    const float speed = input.throttle();
    auto away = [&](float notches) {
        input.feed({InputEvent::Wheel, seconds_since_start(), 0, 0, notches, false});
        for (int i = 0; i < 120; ++i) camera.update(1 / 60.0, std::nullopt);
        return length(camera.view().pos - world.get<Transform>(id)->pos_m);
    };
    const double usual = away(0), near = away(3), nearest = away(50), far = away(-60), ship = world.catalog->ships.at("x_wing_t65b").length_m;
    MESSAGE("view from ", usual / ship, " ship lengths, after 3 notches ", near / ship, ", at the nearest ", nearest / ship, ", at the farthest ", far / ship);
    CHECK(near < 0.75 * usual);
    CHECK(nearest > 0.6 * ship);
    CHECK(nearest < 1.2 * ship);
    CHECK(far > 5 * usual);
    CHECK(input.throttle() == speed);

    // Mistakes in the key files are named.
    const Json actions = Json::parse(*read_text(project_root() / "data/input/actions.json"));
    Json keys = {{"contexts", {{"global", {{"key:p", "pause"}}}, {"fighter", {{"key:p", "throttle_up"}, {"key:hyper", "throttle_up"}, {"key:r", "throtle"}}}}}};
    const auto p = Input::problems(keys, actions, access.commands);
    auto has = [&](const char* text) { return std::ranges::any_of(p, [&](const auto& x) { return x.find(text) != std::string::npos; }); };
    CHECK(has("key:p is already used everywhere"));
    CHECK(has("no input called key:hyper"));
    CHECK(has("\"throtle\", which is not in actions.json"));
}

TEST_CASE("every missile leaves a line behind its smoke that outlasts the motor and the missile") {
    static Jobs jobs(4);
    const auto data = ready_data();
    int kinds = 0;
    for (const auto& [id, w] : data->weapons) {
        if (!w.flight) continue;
        ++kinds;
        CAPTURE(w.id);
        World world{1};
        Access access(world, jobs);
        world.catalog = data;
        access.reload_data();
        Loop loop(access);
        SceneFeed feed(access);
        double now = seconds_since_start();
        auto after = [&](int ticks) -> const std::vector<SceneTrail>& { for (int i = 0; i < ticks; ++i) loop.tick_once(); feed.begin_frame(now += 1.0 / 60); return feed.scene().trails; };
        REQUIRE(access.run({{"cmd", "weapon.spawn_missile"}, {"args", {{"weapon", w.id}, {"side", "a"}, {"at", {{"fwd_m", 0}}}}}}, Caller::Test)["ok"] == true);
        after(60 * 3);
        REQUIRE(world.missiles.size() == 1);
        world.missiles[0].fuel_s = 0;  // burnt out
        {
            const auto& t = after(60 * 3);
            REQUIRE(t.size() == 1);
            CHECK(t[0].missile == world.missiles[0].id);
            CHECK(!t[0].points.front().burnt);  // the line goes on while it coasts
            CHECK(std::ranges::any_of(t[0].points, &TrailPoint::burnt));
            CHECK(length(t[0].origin + t[0].points.back().at) < w.flight->body_m + w.flight->eject_mps + 10);  // from where it left
            CHECK(length(t[0].origin + t[0].points.front().at - world.missiles[0].pos_m) < 0.15 * w.speed_mps + 60);  // to where it is
            CHECK(t[0].points.size() < 60);  // a straight line needs few points
        }
        world.missiles[0].hp = 0;  // shot down
        {
            const auto& t = after(60);
            CHECK(world.missiles.empty());
            REQUIRE(t.size() == 1);
            CHECK(t[0].missile == 0);
        }
        CHECK(!after(int(60 * (data->rules.missiles.trail_s - 5))).empty());
        CHECK(after(60 * 6).empty());  // and then it has faded
        REQUIRE(access.run({{"cmd", "weapon.spawn_missile"}, {"args", {{"weapon", w.id}, {"side", "a"}, {"at", {{"fwd_m", 0}}}}}}, Caller::Test)["ok"] == true);
        after(60 * 2);
        world.missiles[0].hp = 0;
        CHECK(after(60).size() == 1);
        REQUIRE(access.run({{"cmd", "ship.despawn_all"}, {"args", Json::object()}}, Caller::Test)["ok"] == true);
        CHECK(after(1).empty());  // a new battle begins with a clean sky
    }
    CHECK(kinds == 6);
}
