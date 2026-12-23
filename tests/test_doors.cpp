// Ships of more than 64 parts, and hangar doors that open: for their own craft, on command, for shots and for collisions.
#include "access/loop.h"

#include "tests/shared.h"

#include <doctest/doctest.h>

using namespace ssg;

namespace {

struct Bay {
    static Jobs& pool() { static Jobs j(4); return j; }
    World world{5};
    Access access;
    Loop loop{access};
    std::map<std::string, int> seen;
    std::string kind = "venator";  // of the ship called v
    explicit Bay(Jobs& jobs = pool()) : access(world, jobs) { world.catalog = ready_data(); }
    Json run(std::string cmd, Json args) {
        const Json r = access.run({{"cmd", cmd}, {"args", args}}, Caller::Test);
        REQUIRE_MESSAGE(r["ok"] == true, r.dump());
        return r["result"];
    }
    u64 ship(const std::string& type, const std::string& id, const char* side, Vec3 at, Vec3 velocity = {}, const char* stance = "none") {
        if (id == "v") kind = type;
        auto place = [](Vec3 p, const char* unit) { return Json{{std::string("right") + unit, p.x}, {std::string("up") + unit, p.y}, {std::string("fwd") + unit, p.z}}; };
        run("ship.spawn", {{"type", type}, {"id", id}, {"side", side}, {"stance", stance}, {"at", place(at, "_m")}, {"velocity", place(velocity, "_mps")}});
        return world.id_of("/ships/" + id);
    }
    void ticks(int n) { for (int i = 0; i < n; ++i) { const u64 last = access.events().empty() ? 0 : access.events().back().id; loop.tick_once(); for (const Event& e : access.events()) if (e.id > last) ++seen[e.type]; } }
    const Hangar& hangar(const char* id) { return *world.get<Hangar>(world.id_of(std::string("/ships/v/hangars/") + id)); }
    HullState now() { const u64 v = world.id_of("/ships/v"); return world.hull_state(world.find(v), type()); }
    const ShipType& type() { return world.catalog->ships.at(kind); }
};
DVec3 at(double right, double up, double fwd) { return {right, up, -fwd}; }

}  // namespace

TEST_CASE("a ship may have eighty parts, and the last ones break off like the first") {
    Bay f;
    CHECK(f.type().zones.size() == 80);
    const u64 v = f.ship("venator", "v", "a", {});
    const std::string last = f.type().zones.back().id;
    REQUIRE(f.type().zones.size() - 1 > 64);
    f.run("damage.detach_zone", {{"ship", "/ships/v"}, {"zone", last}});
    f.ticks(3);
    const Hull& h = *f.world.get<Hull>(v);
    CHECK(h.lost().has(79));
    CHECK_FALSE(h.lost().has(15));  // 79 - 64: the mark must not wrap round
    CHECK_FALSE(h.destroyed);
    World next(1);
    REQUIRE_FALSE(next.load_bytes(f.world.save_bytes()));
    CHECK(next.hash().total == f.world.hash().total);
}

TEST_CASE("a few fighters leave by the hatch, many by the great doors, and both shut again") {
    Bay f;
    f.ship("venator", "v", "a", {});
    f.ticks(2);
    CHECK(f.hangar("main_hangar").doors == 0);
    CHECK(f.now().open == HullState{}.open);

    for (const u32 few : {3u, 12u}) {
        CAPTURE(few);
        const u32 out = f.hangar("main_hangar").out;
        f.run("hangar.launch", {{"ship", "/ships/v"}, {"count", few}});
        float hatch = 0, doors = 0;
        for (int i = 0; i < 60 * 45; ++i) { f.ticks(1); const Hangar& h = f.hangar("main_hangar"); hatch = std::max(hatch, h.hatch); doors = std::max(doors, h.doors); }
        CHECK(f.hangar("main_hangar").out == out + few);
        CHECK(hatch == (few == 3 ? 1.f : 0.f));
        CHECK(doors == (few == 3 ? 0.f : 1.f));
        CHECK(f.seen["collision.impact"] == 0);  // nobody flies into a door
        f.ticks(60 * 25);
        CHECK(f.hangar("main_hangar").doors == 0);
        CHECK(f.hangar("main_hangar").hatch == 0);
    }
    CHECK(f.seen["hangar.opening"] >= 2);
    CHECK(f.seen["hangar.closed"] >= 2);

    f.run("hangar.recall", {{"ship", "/ships/v"}});
    f.ticks(60 * 150);
    CHECK(f.hangar("main_hangar").stored == 120);
    CHECK(f.hangar("main_hangar").out == 0);
    CHECK(f.hangar("main_hangar").doors == 0);
}

TEST_CASE("fighters called home do not fly into each other, whenever it happens") {
    int impacts = 0;
    for (const int wait : {5, 19, 48, 77, 95, 131}) {
        Bay f;
        f.ship("venator", "v", "a", {});
        f.run("hangar.launch", {{"ship", "/ships/v"}, {"count", 16}});
        f.ticks(60 * (35 + wait));
        f.run("hangar.recall", {{"ship", "/ships/v"}});
        f.ticks(60 * 120);
        MESSAGE(wait, " s: ", f.seen["collision.impact"], " touches, ", f.hangar("main_hangar").out, " still out");
        CHECK(f.hangar("main_hangar").out == 0);
        impacts += f.seen["collision.impact"];
    }
    CHECK(impacts <= 2);  // of 96 craft
}

TEST_CASE("open doors let shots and ships through; shut ones do not") {
    Bay f;
    f.ship("venator", "v", "a", {});
    f.ticks(2);
    const ShipType& t = f.type();
    const auto lid = t.first(at(8, 300, 400), at(8, -5, 400), f.now());
    REQUIRE(lid);
    CHECK(t.zones[lid->zone].id == "bay_door_s");

    f.run("hangar.doors", {{"ship", "/ships/v"}, {"order", "open"}});
    f.ticks(60 * 16);
    for (const DoorType& d : t.doors) { CAPTURE(d.id); CHECK(f.now().open[size_t(&d - t.doors.data())] == doctest::Approx(d.hatch ? 0.f : 1.f)); }
    CHECK_FALSE(t.first(at(8, 300, 400), at(8, -5, 400), f.now()));   // down to the flight deck
    CHECK(t.first(at(8, 300, 400), at(8, -40, 400), f.now()));        // which is there
    CHECK_FALSE(t.first(at(0, 5, 900), at(0, 5, 100), f.now()));      // in at the bow, over the folded gate
    CHECK_FALSE(t.first(at(400, 3, -84), at(70, 3, -84), f.now()));   // and into the side hangar

    // A fighter drops through the opening without touching anything. With the doors shut it does not get in.
    for (const bool open : {true, false}) {
        CAPTURE(open);
        f.run("hangar.doors", {{"ship", "/ships/v"}, {"order", open ? "open" : "shut"}});
        f.ticks(60 * 16);
        f.seen.clear();
        f.ship("x_wing_t65b", open ? "in" : "bump", "a", {0, 75, 420}, {0, -20, 0});
        f.ticks(60 * 2);
        CHECK((f.seen["collision.impact"] > 0) == !open);
        f.run("ship.despawn", {{"ship", open ? "/ships/in" : "/ships/bump"}});
    }
}

TEST_CASE("a door that is shot off leaves the way free for good") {
    Bay f;
    f.ship("venator", "v", "a", {});
    for (const char* z : {"bay_door_s", "bay_door_p"}) f.run("damage.detach_zone", {{"ship", "/ships/v"}, {"zone", z}});
    f.ticks(3);
    CHECK_FALSE(f.type().first(at(8, 300, 400), at(8, -5, 400), f.now()));
    f.run("hangar.launch", {{"ship", "/ships/v"}, {"count", 6}});
    f.ticks(60 * 40);
    CHECK(f.hangar("main_hangar").out == 6);
}

TEST_CASE("the Star Destroyer has a hundred parts and three hangars, each with doors of its own") {
    Bay f;
    f.ship("isd_imperial_1", "v", "a", {});
    f.ticks(2);
    const ShipType& t = f.type();
    CHECK(t.zones.size() == 100);
    CHECK(t.turrets.size() == 135);
    REQUIRE(t.hangars.size() == 3);
    u32 craft = 0;
    for (const HangarType& h : t.hangars) craft += h.count;
    CHECK(craft == 72);
    auto zone = [&](DVec3 from, DVec3 to) { const auto hit = t.first(from, to, f.now()); return hit ? t.zones[hit->zone].id : std::string("nothing"); };
    const DVec3 below = at(14.6, -300, 257), racks = at(14.6, 4, 257), bay = at(8, -48, 250), rooms = at(8, -48, 115), ahead = at(0, -40, 490), boats = at(0, -40, 422);
    CHECK(zone(below, at(14.6, -20, 257)) == "nothing");  // the bay itself lies open
    CHECK(zone(below, racks) == "tie_door_s");
    CHECK(zone(bay, rooms) == "dropship_door");
    CHECK(zone(ahead, boats) == "boat_door");

    // On command every hangar opens its own doors only.
    for (const HangarType& h : t.hangars) {
        CAPTURE(h.id);
        f.run("hangar.doors", {{"ship", "/ships/v"}, {"hangar", h.id}, {"order", "open"}});
        f.ticks(60 * 11);
        for (const HangarType& other : t.hangars) CHECK(f.hangar(other.id.c_str()).doors == (&other == &h ? 1.f : 0.f));
        f.run("hangar.doors", {{"ship", "/ships/v"}, {"hangar", h.id}, {"order", "shut"}});
        f.ticks(60 * 11);
    }
    f.run("hangar.doors", {{"ship", "/ships/v"}, {"order", "auto"}});

    // Fighters open them for themselves, and they shut behind the last one.
    f.run("hangar.launch", {{"ship", "/ships/v"}, {"count", 4}});
    f.ticks(60 * 30);
    for (const HangarType& h : t.hangars) { CAPTURE(h.id); CHECK(f.hangar(h.id.c_str()).out == 4); }
    f.ticks(60 * 25);
    for (const HangarType& h : t.hangars) { CAPTURE(h.id); CHECK(f.hangar(h.id.c_str()).doors == 0); }
    CHECK(f.seen["collision.impact"] == 0);
    f.run("hangar.recall", {{"ship", "/ships/v"}});
    f.ticks(60 * 150);
    for (const HangarType& h : t.hangars) { CAPTURE(h.id); CHECK(f.hangar(h.id.c_str()).out == 0); CHECK(f.hangar(h.id.c_str()).stored == h.count); }

    f.run("hangar.doors", {{"ship", "/ships/v"}, {"order", "open"}});
    f.ticks(60 * 12);
    CHECK(zone(below, racks) == "nothing");
    CHECK(zone(bay, rooms) == "nothing");
    CHECK(zone(ahead, boats) == "nothing");
}
