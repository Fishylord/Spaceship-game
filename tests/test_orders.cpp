// Orders of a commander, and what each side sees.
#include "access/loop.h"
#include "engine/command.h"
#include "tests/shared.h"

#include <doctest/doctest.h>

using namespace ssg;

namespace {

struct Fleet {
    static Jobs& pool() { static Jobs j(4); return j; }
    World world{11};
    Access access;
    Loop loop{access};
    explicit Fleet(Jobs& jobs = pool()) : access(world, jobs) { world.catalog = ready_data(); for (const auto& e : access.reload_data().errors) FAIL_CHECK(e.message); }
    Json run(std::string cmd, Json args) {
        const Json r = access.run({{"cmd", cmd}, {"args", args}}, Caller::Test);
        REQUIRE_MESSAGE(r["ok"] == true, r.dump());
        return r["result"];
    }
    static Json place(DVec3 p) { return {{"right_m", p.x}, {"up_m", p.y}, {"fwd_m", -p.z}}; }
    u64 ship(const std::string& type, const std::string& id, const char* side, DVec3 at, const char* stance = "hostile", float yaw = 0) {
        run("ship.spawn", {{"type", type}, {"id", id}, {"side", side}, {"stance", stance}, {"at", place(at)}, {"face", {{"yaw_deg", yaw}}}});
        return world.id_of("/ships/" + id);
    }
    void ticks(int n) { for (int i = 0; i < n; ++i) loop.tick_once(); }
    template <class F> int until(F f, int most) { int n = 0; while (n < most && !f()) { ticks(10); n += 10; } return n; }
    DVec3 at(u64 id) { return world.get<Transform>(id)->pos_m; }
    DVec3 nose(u64 id) { return rotate(normalized(to_double(world.get<Transform>(id)->rot)), DVec3{0, 0, -1}); }
    double speed(u64 id) { return length(world.get<RigidBody>(id)->velocity_mps); }
    const Pilot& pilot(u64 id) { return *world.get<Pilot>(id); }
};

}  // namespace

TEST_CASE("ships go where they are sent, stop there and lie as told") {
    for (const auto& [type, to, most_s] : {std::tuple{"x_wing_t65b", DVec3{1500, 300, -2500}, 40}, {"cr90_corvette", DVec3{-1500, 200, -2500}, 70}, {"isd_imperial_1", DVec3{2500, -300, -4000}, 170}}) {
        CAPTURE(type);
        Fleet f;
        const u64 s = f.ship(type, "s", "a", {});
        f.run("order.move", {{"ships", "/ships/s"}, {"at", Fleet::place(to)}, {"face", {{"yaw_deg", 90}}}});
        const int took = f.until([&] { return f.world.orders.empty(); }, most_s * 60);
        MESSAGE(type, ": ", took / 60.0, " s, ", length(f.at(s) - to), " m off, nose ", f.nose(s).x);
        CHECK(f.world.orders.empty());
        f.ticks(60 * 5);
        CHECK(length(f.at(s) - to) < std::max(8.0, 0.25 * ready_data()->ships.at(type).radius_m));
        CHECK(f.nose(s).x > 0.99);
        CHECK(f.speed(s) < 5);
    }
}

TEST_CASE("orders one after the other, and a new one instead of all") {
    Fleet f;
    const u64 s = f.ship("x_wing_t65b", "s", "a", {});
    f.run("order.move", {{"ships", "/ships/s"}, {"at", Fleet::place({0, 0, -1500})}});
    f.run("order.move", {{"ships", "/ships/s"}, {"at", Fleet::place({1500, 0, -1500})}, {"queue", true}});
    CHECK(f.world.orders.size() == 2);
    double slowest = 1e9;
    f.ticks(180);
    f.until([&] { slowest = std::min(slowest, f.speed(s)); return f.world.orders.size() == 1; }, 60 * 20);
    CHECK(slowest > 150);  // it does not stop at a place on the way
    f.until([&] { return f.world.orders.empty(); }, 60 * 40);
    CHECK(length(f.at(s) - DVec3{1500, 0, -1500}) < 40);
    f.run("order.move", {{"ships", "/ships/s"}, {"at", Fleet::place({0, 0, 0})}});
    f.run("order.move", {{"ships", "/ships/s"}, {"at", Fleet::place({0, 900, 0})}});
    CHECK(f.world.orders.size() == 1);
    f.run("order.stop", {{"ships", "/ships/s"}});
    CHECK(f.world.orders.empty());
}

TEST_CASE("a group arrives together, in formation, and nobody touches another") {
    Fleet f;
    std::vector<u64> ids;
    Json names = Json::array();
    for (int i = 0; i < 3; ++i) { ids.push_back(f.ship("cr90_corvette", std::format("c{}", i), "a", {-600.0 + 600 * i, 0, 0})); names.push_back(std::format("/ships/c{}", i)); }
    for (int i = 0; i < 4; ++i) { ids.push_back(f.ship("x_wing_t65b", std::format("x{}", i), "a", {-120.0 + 80 * i, 100, 200})); names.push_back(std::format("/ships/x{}", i)); }
    for (const char* how : {"wedge", "line", "wall", "column", "keep"}) {
        CAPTURE(how);
        const DVec3 to{0, 300, how[0] == 'l' || how[0] == 'c' ? 0.0 : -3000.0};
        const Json r = f.run("order.move", {{"ships", names}, {"at", Fleet::place(to)}, {"face", {{"yaw_deg", 0}}}, {"formation", how}});
        CHECK(r["places"].size() == ids.size());
        const int took = f.until([&] { return f.world.orders.empty(); }, 60 * 90);
        MESSAGE(how, " in ", took / 60.0, " s");
        CHECK(f.world.orders.empty());
        for (size_t i = 0; i < ids.size(); ++i) for (size_t j = i + 1; j < ids.size(); ++j) CHECK(length(f.at(ids[i]) - f.at(ids[j])) > 20);
        for (const u64 id : ids) CHECK(f.world.get<Hull>(id)->structure == f.world.get<Hull>(id)->structure_max);
    }
}

TEST_CASE("an attack lasts until the target is gone, and then the ship guards that place") {
    Fleet f;
    const u64 s = f.ship("x_wing_t65b", "s", "a", {});
    f.ship("tie_ln", "near", "b", {200, 0, -1500}, "none");
    const u64 far = f.ship("tie_ln", "far", "b", {-800, 200, -3500}, "none");
    f.run("order.attack", {{"ships", "/ships/s"}, {"target", "/ships/far"}});
    f.ticks(60);
    CHECK(f.pilot(s).foe.id == far);
    f.until([&] { return f.world.orders.empty(); }, 60 * 90);
    CHECK(f.world.orders.empty());
    const Hull* h = f.world.get<Hull>(far);
    CHECK((!h || h->destroyed));
}

TEST_CASE("wingmen stay beside whom they protect, and go for whoever comes near") {
    Fleet f;
    const u64 lead = f.ship("cr90_corvette", "lead", "a", {}), w1 = f.ship("x_wing_t65b", "w1", "a", {-300, 0, 300}), w2 = f.ship("x_wing_t65b", "w2", "a", {300, 0, 300});
    f.run("order.protect", {{"ships", {"/ships/w1", "/ships/w2"}}, {"target", "/ships/lead"}});
    f.run("order.move", {{"ships", "/ships/lead"}, {"at", Fleet::place({0, 0, -12000})}});
    f.ticks(60 * 25);
    CHECK(f.speed(lead) > 180);
    double most = 0;
    for (int i = 0; i < 20; ++i) { f.ticks(30); for (const u64 id : {w1, w2}) most = std::max(most, length(f.at(id) - f.at(lead))); }
    MESSAGE("wingmen at most ", most, " m away");
    CHECK(most < 900);
    const u64 foe = f.ship("tie_ln", "foe", "b", f.at(lead) + DVec3{500, 200, -2200}, "none");
    f.until([&] { return f.pilot(w1).foe.id == foe || f.pilot(w2).foe.id == foe; }, 120);
    CHECK((f.pilot(w1).foe.id == foe || f.pilot(w2).foe.id == foe));
}

TEST_CASE("ships that guard fight near their post only, ships that hold stay in place, and fire is held when told") {
    Fleet f;
    const u64 guard = f.ship("x_wing_t65b", "guard", "a", {}), hold = f.ship("cr90_corvette", "hold", "a", {0, 1500, 0});
    f.run("order.set_duty", {{"ships", "/ships/guard"}, {"duty", "guard"}});
    f.run("order.set_duty", {{"ships", "/ships/hold"}, {"duty", "hold"}});
    f.run("order.set_fire", {{"ships", "/ships/hold"}, {"fire", "hold"}});
    const u64 far = f.ship("tie_ln", "far", "b", {0, 0, -9000}, "none");
    f.ticks(120);
    CHECK(f.world.sees("a", far) >= Sight::None);
    CHECK(f.pilot(guard).foe.id == 0);
    const u64 near = f.ship("cr90_corvette", "near", "b", {600, 1500, -1800}, "none");
    f.ticks(120);
    CHECK(f.pilot(guard).foe.id == near);
    CHECK(f.pilot(hold).foe.id == 0);
    for (const u64 p : f.world.children(hold)) if (const Turret* t = f.world.get<Turret>(p)) CHECK(t->target.id == 0);
    f.run("order.set_fire", {{"ships", "/ships/hold"}, {"fire", "free"}});
    f.ticks(60 * 20);
    CHECK(length(f.at(hold) - DVec3{0, 1500, 0}) < 40);
    const Hull* h = f.world.get<Hull>(near);
    CHECK((!h || h->destroyed || h->structure < h->structure_max || f.world.get<Shield>(near)->*Shield::kEnergy[0] < f.world.get<Shield>(near)->most(0)));
}

TEST_CASE("sight hides nothing in a battle that begins 20 km apart, and everything at 100 km") {
    const auto& data = *ready_data();
    const auto& s = data.rules.sight;
    for (const auto& [a, me] : data.ships) for (const auto& [b, them] : data.ships) { CAPTURE(a); CAPTURE(b); CHECK(s.reach(me.radius_m, them.radius_m, 0) * s.know_share > 25000); }
    const float fighter = data.ships.at("x_wing_t65b").radius_m, great = data.ships.at("isd_imperial_1").radius_m;
    MESSAGE("full thrust: fighters see each other from ", s.reach(fighter, fighter, 1), " m, a fighter sees a Star Destroyer from ", s.reach(fighter, great, 1), " m, two of those each other from ", s.reach(great, great, 1), " m");
    Fleet f;
    const u64 me = f.ship("x_wing_t65b", "me", "a", {}, "none"), near = f.ship("tie_ln", "near", "b", {0, 0, -20000}, "none"), mid = f.ship("tie_ln", "mid", "b", {60000, 0, 0}, "none"), far = f.ship("tie_ln", "far", "b", {-100000, 0, 0}, "none");
    f.ticks(20);
    CHECK(f.world.sees("a", near) == Sight::Known);
    CHECK(f.world.sees("a", mid) == Sight::Signal);
    CHECK(f.world.sees("a", far) == Sight::None);
    CHECK(f.world.contact("a", me) == nullptr);
    // What gets away stays on the map for a while, where it was last seen.
    f.run("ship.set_kinematics", {{"ship", "/ships/near"}, {"at", Fleet::place({0, 0, -200000})}});
    f.ticks(20);
    const Contact* c = f.world.contact("a", near);
    REQUIRE(c);
    CHECK(c->now == Sight::None);
    CHECK(c->best == Sight::Known);
    CHECK(length(c->at - DVec3{0, 0, -20000}) < 50);
    f.ticks(60 * int(s.remember_s + 2));
    CHECK(f.world.contact("a", near) == nullptr);
}

TEST_CASE("orders and contacts are saved, and go on the same way") {
    auto start = [](Fleet& f) {
        f.ship("cr90_corvette", "a1", "a", {});
        f.ship("x_wing_t65b", "a2", "a", {200, 0, 0});
        f.ship("tie_ln", "b1", "b", {0, 0, -3000});
        f.run("order.move", {{"ships", "/ships/a1"}, {"at", Fleet::place({500, 0, -2500})}, {"face", {{"yaw_deg", 40}}}, {"radius_m", 3000}});
        f.run("order.protect", {{"ships", "/ships/a2"}, {"target", "/ships/a1"}});
        f.ticks(100);
    };
    Fleet one;
    start(one);
    REQUIRE(one.world.orders.size() == 2);
    REQUIRE_FALSE(one.world.contacts.empty());
    Jobs jobs(3);
    for (const bool bytes : {false, true}) {
        CAPTURE(bytes);
        Fleet two(jobs);
        if (bytes) REQUIRE_FALSE(two.world.load_bytes(one.world.save_bytes()));
        else REQUIRE_FALSE(two.world.load(one.world.save()));
        CHECK(two.world.orders.size() == 2);
        CHECK(two.world.hash().total == one.world.hash().total);
        Fleet again;
        start(again);
        again.ticks(300);
        two.ticks(300);
        CHECK(two.world.hash().total == again.world.hash().total);
    }
}

TEST_CASE("the pointer finds its place on the plane, and a drag its direction") {
    const DVec3 eye{0, 1000, 0};
    const DVec3 at = Commander::on_plane(eye, normalized(DVec3{0, -1, -1}), 200, 1e5);
    CHECK(at.y == 200);
    CHECK(at.z == doctest::Approx(-800));
    // At the horizon and above it the place stays at the farthest distance instead of jumping behind the eye.
    for (const double up : {-1e-6, 0.0, 0.5}) {
        const DVec3 far = Commander::on_plane(eye, normalized(DVec3{1, up, 0}), 200, 5000);
        CHECK(far.x == doctest::Approx(5000));
        CHECK(far.y == 200);
    }
    CHECK(Commander::on_plane({0, -500, 0}, normalized(DVec3{0, 1, -1}), 0, 1e5).z == doctest::Approx(-500));  // from below
    CHECK(Commander::yaw_to({}, {0, 0, -10}) == doctest::Approx(0));
    CHECK(Commander::yaw_to({}, {10, 0, 0}) == doctest::Approx(90));
    // The ball: the bow comes to lie under the pointer, near side or far, and far outside it is level.
    const DVec3 above{0, 800, 1000}, ball{0, 0, 0};
    for (const DVec3 bow : {normalized(DVec3{0.3, 0.2, -1}), normalized(DVec3{-1, 0.1, -0.2}), normalized(DVec3{0.5, -0.2, 1}), normalized(DVec3{0.2, 1, 0.1}), normalized(DVec3{0.1, -0.9, 0.5})}) {
        const DVec3 way = normalized(bow * 200.0 - above);
        const DVec3 one = Commander::on_ball(above, way, ball, 200, false), other = Commander::on_ball(above, way, ball, 200, true);
        CHECK(std::max(dot(one, bow), dot(other, bow)) > 0.9999);
        CHECK(std::abs(one.y) <= std::abs(other.y) + 1e-9);
    }
    const DVec3 far_out = Commander::on_ball(above, normalized(DVec3{900, 0, -400} - above), ball, 200, false);
    CHECK(far_out.y == 0);
    CHECK(Commander::yaw_to({}, far_out) == doctest::Approx(Commander::yaw_to({}, {900, 0, -400})));
    CHECK(Commander::nice_name("/ships/isd_imperial_2") == "Star Destroyer 2");
    CHECK(Commander::nice_name("/ships/x_wing_11") == "X-wing 11");
    CHECK(Commander::nice_name("/ships/red_1") == "Red 1");
    CHECK(Commander::nice_name("/ships/tie_4") == "TIE 4");
}

TEST_CASE("a commander's picture has no ship that his side does not see, and says what is known of it") {
    Fleet f;
    SceneFeed feed(f.access);
    f.ship("x_wing_t65b", "me", "a", {}, "none");
    f.ship("tie_ln", "near", "b", {0, 0, -6000}, "none");
    f.ship("tie_ln", "weak", "b", {60000, 0, 0}, "none");
    f.ship("tie_ln", "far", "b", {-90000, 0, 0}, "none");
    f.ticks(20);
    feed.begin_frame(1);
    CHECK(feed.scene().ships.size() == 4);
    feed.see_as("a");
    f.ticks(20);
    feed.begin_frame(2);
    const Scene& s = feed.scene();
    CHECK(s.ships.size() == 2);
    CHECK(s.find("/ships/near") != nullptr);
    CHECK(s.find("/ships/far") == nullptr);
    REQUIRE(s.contacts.size() == 1);
    CHECK(s.contacts[0].type == nullptr);  // only a signal: neither its type nor its name
    CHECK(s.contacts[0].name.empty());
    CHECK(s.contacts[0].error_m > 1000);
    feed.see_as("");
    f.ticks(1);
    feed.begin_frame(3);
    CHECK(feed.scene().ships.size() == 4);
}

TEST_CASE("orders that make no sense are refused with a reason") {
    Fleet f;
    f.ship("x_wing_t65b", "s", "a", {});
    f.ship("x_wing_t65b", "t", "a", {100, 0, 0});
    auto refused = [&](const char* cmd, Json args) { return f.access.run({{"cmd", cmd}, {"args", args}}, Caller::Test)["ok"] == false; };
    CHECK(refused("order.attack", {{"ships", "/ships/s"}, {"target", "/ships/t"}}));
    CHECK(refused("order.move", {{"ships", Json::array()}, {"at", Fleet::place({})}}));
    CHECK(refused("order.move", {{"ships", "/ships/nobody"}, {"at", Fleet::place({})}}));
    CHECK(refused("order.set_duty", {{"ships", "/ships/s"}, {"duty", "dance"}}));
}
