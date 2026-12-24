// Squadrons of a carrier: their orders, circling, replacements and coming home.
#include "access/loop.h"
#include "tests/shared.h"

#include <doctest/doctest.h>

#include <numbers>

using namespace ssg;

namespace {

struct Carrier {
    static Jobs& pool() { static Jobs j(4); return j; }
    World world{11};
    Access access;
    Loop loop{access};
    u64 id{};
    explicit Carrier(const std::string& type = "vsd_victory_1", Jobs& jobs = pool()) : access(world, jobs) {
        world.catalog = ready_data();
        for (const auto& e : access.reload_data().errors) FAIL_CHECK(e.message);
        id = ship(type, "c", "a", {});
    }
    Json ask(std::string cmd, Json args) { return access.run({{"cmd", cmd}, {"args", args}}, Caller::Test); }
    Json run(std::string cmd, Json args) { const Json r = ask(cmd, args); REQUIRE_MESSAGE(r["ok"] == true, r.dump()); return r["result"]; }
    Json order(const char* what, Json more = Json::object()) { more["ship"] = "/ships/c"; more["order"] = what; return run("squadron.order", more); }
    u64 ship(const std::string& type, const std::string& name, const char* side, DVec3 at, const char* stance = "none") {
        run("ship.spawn", {{"type", type}, {"id", name}, {"side", side}, {"stance", stance}, {"at", {{"right_m", at.x}, {"up_m", at.y}, {"fwd_m", -at.z}}}});
        return world.id_of("/ships/" + name);
    }
    void ticks(int n) { for (int i = 0; i < n; ++i) loop.tick_once(); }
    template <class F> int until(F f, int most) { int n = 0; while (n < most && !f()) { ticks(10); n += 10; } return n; }
    std::vector<u64> craft(int squadron = -1) {  // the size of a squadron of the Victory is 6
        std::vector<u64> out;
        for (const auto& [c, e] : world.ordered()) if (const Berth* b = world.reg.try_get<Berth>(e); b && b->home.id == id && !world.get<Hull>(c)->destroyed && (squadron < 0 || int(b->place / 6) == squadron)) out.push_back(c);
        return out;
    }
    bool all(const std::vector<u64>& who, OrderKind kind, u64 target) { return !who.empty() && std::ranges::all_of(who, [&](u64 c) { const Order* o = world.order_of(c); return o && o->kind == kind && o->target.id == target; }); }
    double far(u64 a, u64 b) { return length(world.get<Transform>(a)->pos_m - world.get<Transform>(b)->pos_m); }
};

}  // namespace

TEST_CASE("a squadron that is told something is sent out, circles its carrier in a chain, and goes with it") {
    Carrier f;
    CHECK(f.access.run({{"cmd", "query.get"}, {"args", {{"paths", "/squadrons"}}}}, Caller::Test)["result"]["rows"][0]["value"].size() == 2);
    f.order("circle", {{"squadron", 2}});
    f.until([&] { return f.craft(1).size() == 6; }, 60 * 60);
    CHECK(f.craft(0).empty());
    REQUIRE(f.craft(1).size() == 6);
    f.ticks(60 * 5);
    CHECK(f.all(f.craft(1), OrderKind::Circle, f.id));
    f.until([&] { return false; }, 60 * 45);
    const double wide = f.world.order_of(f.craft(1)[0])->radius_m;
    double least = 1e9, most = 0, nearest = 1e9, turned = 0;
    std::map<u64, double> last;
    for (int i = 0; i < 60 * 40; i += 10) {
        f.ticks(10);
        const auto who = f.craft(1);
        for (const u64 c : who) {
            const DVec3 d = f.world.get<Transform>(c)->pos_m - f.world.get<Transform>(f.id)->pos_m;
            const double r = std::hypot(d.x, d.z), a = std::atan2(d.z, d.x);
            least = std::min(least, r); most = std::max(most, r);
            if (last.contains(c)) turned += std::remainder(a - last[c], 2 * std::numbers::pi);
            last[c] = a;
            for (const u64 o : who) if (o != c) nearest = std::min(nearest, f.far(c, o));
        }
    }
    MESSAGE("circle of ", wide, " m: between ", least, " and ", most, ", ", nearest, " m apart, ", turned / 6 / 2 / std::numbers::pi, " times round in 40 s");
    CHECK(least > 0.75 * wide);
    CHECK(most < 1.25 * wide);
    CHECK(nearest > 30);
    CHECK(turned / 6 > 2);
}

TEST_CASE("squadrons follow orders of their own, and the new ones take over the order of the lost") {
    Carrier f;
    const u64 foe = f.ship("cr90_corvette", "foe", "b", {0, 0, -9000});
    f.order("protect", {{"squadron", 1}});
    f.order("attack", {{"squadron", 2}, {"target", "/ships/foe"}});
    f.until([&] { return f.craft().size() == 12; }, 60 * 90);
    f.ticks(60 * 5);
    REQUIRE(f.craft(0).size() == 6);
    REQUIRE(f.craft(1).size() == 6);
    CHECK(f.all(f.craft(0), OrderKind::Protect, f.id));
    CHECK(f.all(f.craft(1), OrderKind::Attack, foe));

    // One craft on its own, and back to its squadron afterwards.
    const u64 one = f.craft(0)[2];
    f.order("circle", {{"craft", {f.world.path_of(one)}}});
    CHECK(f.world.order_of(one)->kind == OrderKind::Circle);
    CHECK(std::ranges::count_if(f.craft(0), [&](u64 c) { return f.world.order_of(c)->kind == OrderKind::Protect; }) == 5);
    f.order("protect", {{"squadron", 1}});
    CHECK(f.all(f.craft(0), OrderKind::Protect, f.id));

    // A loss is made good, in the same squadron.
    f.run("ship.despawn", {{"ship", f.world.path_of(f.craft(0)[1])}});
    f.ticks(20);
    CHECK(f.craft(0).size() == 5);
    f.order("launch", {{"squadron", 1}});
    f.until([&] { return f.craft(0).size() == 6; }, 60 * 40);
    f.ticks(60 * 5);
    REQUIRE(f.craft(0).size() == 6);
    CHECK(f.all(f.craft(0), OrderKind::Protect, f.id));

    // The target is gone: its squadron comes back to protect the carrier.
    f.run("ship.despawn", {{"ship", "/ships/foe"}});
    f.ticks(30);
    CHECK(f.all(f.craft(1), OrderKind::Protect, f.id));
}

TEST_CASE("one squadron is called home and stays, the other flies on; what makes no sense is refused") {
    Carrier f;
    f.order("circle");
    f.until([&] { return f.craft().size() == 12; }, 60 * 90);
    f.ticks(60 * 10);
    const u32 before = f.world.get<Hangar>(f.world.id_of("/ships/c/hangars/tie_hangar"))->stored;
    f.order("home", {{"squadron", 1}});
    f.until([&] { return f.craft(0).empty(); }, 60 * 180);
    CHECK(f.craft(0).empty());
    CHECK(f.craft(1).size() == 6);
    f.ticks(60 * 20);
    CHECK(f.craft(0).empty());
    CHECK(f.world.get<Hangar>(f.world.id_of("/ships/c/hangars/tie_hangar"))->stored == before + 6);
    // Its captain may send out more, but not of the squadron that is to stay.
    for (const u64 p : f.world.children(f.id)) if (Hangar* h = f.world.find_part<Hangar>(p)) h->wanted = 6;
    f.ticks(60 * 15);
    CHECK(f.craft(0).empty());
    // All home, then only one out again.
    f.run("hangar.recall", {{"ship", "/ships/c"}});
    f.ticks(60);
    f.order("protect", {{"squadron", 1}});
    f.until([&] { return f.craft(1).empty() && f.craft(0).size() == 6; }, 60 * 240);
    CHECK(f.craft(1).empty());
    CHECK(f.craft(0).size() == 6);

    f.ship("x_wing_t65b", "x", "a", {3000, 0, 0});
    CHECK(f.ask("squadron.order", {{"ship", "/ships/x"}, {"order", "home"}})["ok"] == false);
    CHECK(f.ask("squadron.order", {{"ship", "/ships/c"}, {"order", "attack"}})["error"]["arg"] == "target");
    CHECK(f.ask("squadron.order", {{"ship", "/ships/c"}, {"order", "attack"}, {"target", "/ships/x"}})["ok"] == false);
    CHECK(f.ask("squadron.order", {{"ship", "/ships/c"}, {"order", "home"}, {"squadron", 3}})["error"]["arg"] == "squadron");
    CHECK(f.ask("squadron.order", {{"ship", "/ships/c"}, {"order", "home"}, {"craft", {"/ships/x"}}})["error"]["arg"] == "craft");
}

TEST_CASE("squadrons are the same after saving, in both ways") {
    Jobs one(1);
    Carrier a, b("vsd_victory_1", one);
    a.ship("cr90_corvette", "foe", "b", {0, 0, -7000}, "hostile");
    a.order("circle", {{"squadron", 1}});
    a.order("attack", {{"squadron", 2}, {"target", "/ships/foe"}});
    a.ticks(60 * 12);
    REQUIRE(!b.world.load_bytes(a.world.save_bytes()));
    CHECK(b.world.hash().total == a.world.hash().total);
    World c{1};
    REQUIRE(!c.load(a.world.save()));
    CHECK(c.hash().total == a.world.hash().total);
    CHECK(c.wings.size() == 2);
    a.ticks(60 * 8);
    b.ticks(60 * 8);
    CHECK(b.world.hash().total == a.world.hash().total);
}
