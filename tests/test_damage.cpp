// Materials, reinforced sides, shield projectors, machines that explode, marks, and ships that come apart.
#include "access/loop.h"
#include "base/files.h"
#include "tests/shared.h"

#include <doctest/doctest.h>

using namespace ssg;

namespace {

struct Dock {
    static Jobs& pool() { static Jobs j(12); return j; }
    World world{1};
    Access access;
    Loop loop{access};
    explicit Dock(Jobs& jobs = pool()) : access(world, jobs) { world.catalog = ready_data(); for (const Error& e : access.reload_data().errors) FAIL_CHECK(e.message); }
    Json run(const char* cmd, Json args) { const Json r = access.run({{"cmd", cmd}, {"args", std::move(args)}}, Caller::Test); REQUIRE_MESSAGE(r["ok"] == true, r.dump()); return r["result"]; }
    static Json place(DVec3 v, const char* unit) { return {{std::string("right_") + unit, v.x}, {std::string("up_") + unit, v.y}, {std::string("fwd_") + unit, -v.z}}; }
    u64 ship(const std::string& type, const std::string& id, DVec3 at = {}, DVec3 v = {}) {
        run("ship.spawn", {{"type", type}, {"id", id}, {"side", id}, {"at", place(at, "m")}, {"velocity", place(v, "mps")}});
        const u64 e = world.id_of("/ships/" + id);
        if (Helm* h = world.find_part<Helm>(e)) h->engaged = false;
        return e;
    }
    void shot(const char* weapon, DVec3 at, DVec3 v) { run("weapon.spawn_projectile", {{"weapon", weapon}, {"at", place(at, "m")}, {"velocity", place(v, "mps")}}); }
    void ticks(int n) { for (int i = 0; i < n; ++i) loop.tick_once(); }
    template <class T> T& part(const std::string& path) { T* p = world.find_part<T>(world.id_of(path)); REQUIRE_MESSAGE(p, path); return *p; }
    void no_shield(u64 id) { if (Shield* s = world.find_part<Shield>(id)) { for (const auto f : Shield::kEnergy) s->*f = 0; s->recharge_per_s = 0; } }
    int count(const char* type) const { int n = 0; for (const auto& e : access.events()) n += e.type == type; return n; }
};
struct Whole { double kg = 0; DVec3 push, twist; };
Whole motion(const Dock& d) {  // of everything, about the origin of the system
    Whole w;
    for (const auto& [id, e] : d.world.ordered()) {
        const Mass* m = d.world.get<Mass>(id);
        if (!m) continue;
        const RigidBody& b = *d.world.get<RigidBody>(id);
        w.kg += m->mass_kg;
        w.push = w.push + b.velocity_mps * m->mass_kg;
    }
    return w;
}

}  // namespace

TEST_CASE("materials and reinforced sides decide how much a hit does") {
    auto hit = [](const char* type, const char* weapon, DVec3 from, DVec3 v) {
        Dock d;
        const u64 s = d.ship(type, "s");
        d.no_shield(s);
        d.shot(weapon, from, v);
        d.ticks(30);
        return d.world.get<Hull>(s)->structure_max - d.world.get<Hull>(s)->structure;
    };
    // The same lance on a Lunar cruiser: from ahead on the reinforced adamantium prow, from above on the same prow, and on its plasteel flank.
    const float ahead = hit("lunar_cruiser", "lance", {40, 150, -3400}, {0, 0, 24000}), above = hit("lunar_cruiser", "lance", {40, 900, -2450}, {0, -24000, 0}),
                flank = hit("lunar_cruiser", "lance", {60, 900, 100}, {0, -24000, 0});
    MESSAGE("lance on a Lunar: prow from ahead ", ahead, ", prow from above ", above, ", middle from above ", flank);
    CHECK(ahead < 0.6f * above);
    CHECK(above < flank);
    // Explosives do more to a TIE's quadanium than to a Fury's plasteel.
    Dock d;
    CHECK(d.world.catalog->material("quadanium").takes[3] > d.world.catalog->material("plasteel").takes[3]);
    CHECK(d.world.catalog->material("no such thing").takes[0] == 1);
}

TEST_CASE("shield projectors carry their share of a shield, and stronger sides hold more") {
    Dock d;
    const u64 s = d.ship("isd_imperial_1", "s");
    d.ticks(2);
    const Shield& sh = *d.world.get<Shield>(s);
    MESSAGE("full: fore ", sh.fore, ", aft ", sh.aft, ", dorsal ", sh.dorsal);
    CHECK(sh.fore == doctest::Approx(300000 * 1.2));
    CHECK(sh.dorsal == doctest::Approx(300000));
    const Vec3 dome = d.part<Module>("/ships/s/modules/dome_s").pos_m;
    d.no_shield(s);  // and shoot it off
    for (int i = 0; i < 40 && d.part<Module>("/ships/s/modules/dome_s").health_frac > 0; ++i) { d.shot("turbolaser_heavy", {dome.x, dome.y + 200, dome.z}, {0, -3000, 0}); d.ticks(6); }
    CHECK(d.part<Module>("/ships/s/modules/dome_s").health_frac == 0);
    CHECK(d.part<Module>("/ships/s/modules/dome_p").health_frac == 1);
    CHECK(d.count("module.destroyed") >= 1);
    d.ticks(2);
    CHECK(sh.dorsal_power == doctest::Approx(0.7));
    CHECK(sh.fore_power == doctest::Approx(0.84));
    CHECK(sh.most(4) == doctest::Approx(210000));
    d.run("damage.repair", {{"ship", "/ships/s"}});
    d.ticks(2);
    CHECK(sh.dorsal == doctest::Approx(300000));
    CHECK(d.world.scars.empty());
}

TEST_CASE("a lost reactor costs power and then blows up; without a bridge nobody reckons the aim") {
    Dock d;
    const u64 s = d.ship("cr90_corvette", "s"), t = d.ship("tie_ln", "t", {0, 0, -900});
    (void)t;
    d.ticks(30);
    CHECK(d.world.get<FireControl>(s)->solved);
    d.run("damage.destroy_module", {{"ship", "/ships/s"}, {"module", "bridge"}});
    d.ticks(5);
    CHECK(d.world.get<Hull>(s)->blind);
    CHECK_FALSE(d.world.get<FireControl>(s)->solved);
    const float before = d.world.get<Hull>(s)->structure;
    d.run("damage.destroy_module", {{"ship", "/ships/s"}, {"module", "reactor"}});
    d.ticks(60);
    CHECK(d.world.get<Hull>(s)->power == doctest::Approx(0.35));
    CHECK(d.world.get<Hull>(s)->structure == before);
    d.ticks(150);
    CHECK(d.count("module.exploded") == 1);
    int holes = 0;
    float widest = 0;
    for (const Scar& c : d.world.scars) if (c.ship.id == s && c.kind == Scar::kBreach) { ++holes; widest = std::max(widest, c.size_m); }
    MESSAGE("the block round it burst open in ", holes, " places, up to ", widest, " m wide");
    CHECK(holes >= 3);
    MESSAGE("CR90 after its reactor: hull ", d.world.get<Hull>(s)->structure, " of ", before, ", zones gutted ", d.count("zone.gutted"), ", pieces broken off ", d.count("ship.broke"));
    CHECK(d.world.get<Hull>(s)->structure < 0.75f * before);
    CHECK(d.count("zone.gutted") >= 1);
}

TEST_CASE("every zone of every ship is joined to the rest") {
    Dock d;
    for (const auto& [id, t] : d.world.catalog->ships) {
        std::set<u32> seen{0};
        for (bool more = true; more;) {
            more = false;
            for (const Joint& j : t.joints) if (seen.contains(j.a) != seen.contains(j.b)) { seen.insert(j.a); seen.insert(j.b); more = true; }
        }
        INFO(id);
        CHECK(seen.size() == t.zones.size());
        CHECK(t.zones.size() <= ZoneSet::kMost);
        CHECK(!t.modules.empty());
    }
}

TEST_CASE("a wing that comes off drifts away as a body of its own, and nothing is gained or lost") {
    Dock d;
    const u64 s = d.ship("x_wing_t65b", "s", {}, {30, 0, -120});
    d.world.find_part<RigidBody>(s)->turn_rate_radps = {0.1f, 0.2f, 0.3f};
    const Whole before = motion(d);
    const Vec3 com = d.world.get<Mass>(s)->com_m;
    d.run("damage.detach_zone", {{"ship", "/ships/s"}, {"zone", "wing_upper_s"}});
    d.ticks(1);
    const u64 w = d.world.id_of("/ships/s_wreck_1");
    REQUIRE(w);
    const Whole after = motion(d);
    CHECK(after.kg == doctest::Approx(before.kg).epsilon(1e-9));
    CHECK(length(after.push - before.push) < 1e-6 * length(before.push));
    CHECK(d.world.get<Mass>(s)->com_m.x < com.x - 0.05f);  // the rest now hangs to the other side
    CHECK(d.world.get<Mass>(w)->com_m.x > 2);
    CHECK_FALSE(d.world.get<Hull>(s)->destroyed);
    CHECK(d.world.get<Hull>(w)->destroyed);
    int dead = 0, all = 0;
    for (const u64 p : d.world.children(s)) if (const Engine* e = d.world.get<Engine>(p); e && !e->thruster) { ++all; dead += e->health_frac == 0; }
    CHECK(all == 4);
    CHECK(dead == 1);  // the engine went with the wing
    d.ticks(120);
    const double far = length(d.world.get<Transform>(w)->pos_m - d.world.get<Transform>(s)->pos_m);
    MESSAGE("two seconds later the wing is ", far, " m from where it was fixed");
    CHECK(far > 5);
    CHECK(far < 100);
    CHECK(d.count("collision.impact") == 0);  // pieces of one ship pass through each other
    // Where the wing was, shots fly through.
    const HitShape& shape = d.world.catalog->ships.at("x_wing_t65b").shape;
    int there = 0, still = 0;
    for (double x = 2; x < 5; x += 0.25) for (double z = -2; z < 5; z += 0.25) { there += shape.first({x, 10, z}, {x, 0.2, z}).has_value(); still += shape.first({x, 10, z}, {x, 0.2, z}, d.world.get<Hull>(s)->lost()).has_value(); }
    CHECK(there > 50);
    CHECK(still == 0);
    // Saved and loaded, it goes on the same.
    World other(1);
    other.catalog = d.world.catalog;
    CHECK_FALSE(other.load_bytes(d.world.save_bytes()));
    CHECK(other.hash().total == d.world.hash().total);
    // Repaired, it is whole again.
    d.run("damage.repair", {{"ship", "/ships/s"}});
    d.ticks(1);
    CHECK(!d.world.get<Hull>(s)->lost());
    CHECK(d.world.get<Mass>(s)->com_m.x == doctest::Approx(com.x).epsilon(1e-3));
}

TEST_CASE("cutting the neck of a CR90 breaks the ship in two") {
    Dock d;
    const u64 s = d.ship("cr90_corvette", "s");
    d.run("damage.detach_zone", {{"ship", "/ships/s"}, {"zone", "neck"}});
    d.ticks(1);
    CHECK(d.count("ship.broke") == 2);  // the neck itself, and the head it carried
    const Hull& h = *d.world.get<Hull>(s);
    const auto& zones = d.world.catalog->ships.at("cr90_corvette").zones;
    for (u32 i = 0; i < zones.size(); ++i) { INFO(zones[i].id); CHECK(h.lost().has(i) == (zones[i].id == "neck" || zones[i].id.starts_with("head") || zones[i].id == "mast")); }
    CHECK(h.blind == false);
    d.ticks(2);
    CHECK(h.blind);  // the bridge went with the head
}

TEST_CASE("steady fire guts a zone, tears it off, and leaves marks of its own kind") {
    Dock d;
    const u64 s = d.ship("isd_imperial_1", "s");
    d.no_shield(s);
    int gutted = -1, off = -1, n = 0;
    for (; n < 400 && off < 0; ++n) {
        const double u = random_unit(3, u64(n), Stream::Spread, 0, 0) - 0.5, v = random_unit(3, u64(n), Stream::Spread, 0, 1) - 0.5;
        d.shot("turbolaser_heavy", {60 * u, 300, -870 + 120 * v}, {0, -3000, 0});
        d.ticks(6);
        if (gutted < 0 && d.count("zone.gutted")) gutted = n + 1;
        if (d.count("ship.broke")) off = n + 1;
    }
    MESSAGE("bow tip of a Star Destroyer: gutted after ", gutted, " heavy bolts, torn off after ", off, "; hull ", d.world.get<Hull>(s)->structure);
    CHECK(gutted > 5);
    CHECK(off > gutted);
    CHECK_FALSE(d.world.get<Hull>(s)->destroyed);
    const u64 w = d.world.id_of("/ships/s_wreck_1");
    REQUIRE(w);
    size_t plasma = 0, breaches = 0;
    for (const Scar& c : d.world.scars) { plasma += c.ship.id == w && c.kind == 0; breaches += c.ship.id == w && c.kind == Scar::kBreach; }
    CHECK(plasma > 0);  // the marks went with the piece
    CHECK(breaches > 0);
    CHECK(d.world.scars.size() < 200);  // hits on one spot share a mark
    d.shot("autocannon_ap", {200, 200, 100}, {0, -2000, 0});
    for (int i = 0; i < 5; ++i) d.shot("cannon_he", {200.0 + 17 * i, 200, 60}, {0, -1200, 0});
    d.ticks(30);
    std::set<u32> kinds;
    for (const Scar& c : d.world.scars) if (c.ship.id == s) kinds.insert(c.kind);
    CHECK(kinds.contains(u32(DamageType::Piercing)));
    CHECK(kinds.contains(u32(DamageType::Explosive)));
}

TEST_CASE("a lost ship breaks into pieces, and there is a limit to them") {
    Dock d;
    for (int i = 0; i < 40; ++i) {
        const std::string id = "t" + std::to_string(i);
        const u64 s = d.ship("tie_ln", id, {i * 60.0, 0, 0});
        d.no_shield(s);
        for (int k = 0; k < 30 && !d.world.get<Hull>(s)->destroyed; ++k) { d.shot("cannon_he", {i * 60.0, 20, 0}, {0, -1200, 0}); d.ticks(2); }
        CHECK(d.world.get<Hull>(s)->destroyed);
    }
    d.ticks(10);
    size_t wrecks = 0;
    for (const auto& [id, e] : d.world.ordered()) if (const Hull* h = d.world.get<Hull>(id)) wrecks += h->from.id != 0;
    MESSAGE("40 TIE fighters lost: ", d.count("ship.broke"), " pieces, ", wrecks, " still about");
    CHECK(wrecks > 20);
    CHECK(wrecks <= 48);
}

TEST_CASE("damage repeats bit for bit") {
    auto fight = [](u32 workers) {
        Jobs jobs(workers);
        Dock d(jobs);
        World& world = d.world;
        auto run = [&](const char* cmd, Json args) { d.run(cmd, std::move(args)); };
        run("ship.spawn", {{"type", "cr90_corvette"}, {"id", "a"}, {"side", "a"}});
        run("ship.spawn", {{"type", "isd_imperial_1"}, {"id", "b"}, {"side", "b"}, {"at", {{"fwd_m", 3000}, {"up_m", -400}}}, {"face", {{"yaw_deg", 180}}}});
        for (const char* s : {"/ships/a", "/ships/b"}) run("weapon.set_self_choose", {{"ship", s}, {"mode", "all"}});
        d.ticks(1500);
        return std::tuple(world.hash().total, world.scars.size(), world.ordered().size());
    };
    const auto one = fight(1), many = fight(12);
    MESSAGE("a corvette against a Star Destroyer, 25 s: ", std::get<1>(one), " marks, ", std::get<2>(one), " objects");
    CHECK(one == many);
    CHECK(std::get<1>(one) > 5);
}
