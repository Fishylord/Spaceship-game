// Shots, damage and fire adjustment against hand-worked numbers.
#include "access/loop.h"
#include "base/files.h"

#include "tests/shared.h"

#include <doctest/doctest.h>

using namespace ssg;

namespace {

constexpr double kDeg = 180 / 3.14159265358979323846;

struct Range {
    static Jobs& pool() { static Jobs j(12); return j; }
    World world{1};
    Access access;
    Loop loop{access};
    explicit Range(Jobs& jobs = pool()) : access(world, jobs) { world.catalog = ready_data(); for (const auto& e : access.reload_data().errors) FAIL_CHECK(e.message); }
    Json run(std::string cmd, Json args) {
        const Json r = access.run({{"cmd", cmd}, {"args", args}}, Caller::Test);
        REQUIRE_MESSAGE(r["ok"] == true, r.dump());
        return r["result"];
    }
    u64 ship(const char* type, const char* id, const char* side, DVec3 at, DVec3 velocity = {}, float yaw = 0) {
        run("ship.spawn", {{"type", type}, {"id", id}, {"side", side}, {"at", {{"right_m", at.x}, {"up_m", at.y}, {"fwd_m", -at.z}}}, {"velocity", {{"right_mps", velocity.x}, {"up_mps", velocity.y}, {"fwd_mps", -velocity.z}}}, {"face", {{"yaw_deg", yaw}}}});
        return world.id_of(std::string("/ships/") + id);
    }
    void coast(u64 id) { world.find_part<Helm>(id)->engaged = false; }
    void shot(const char* weapon, DVec3 at, DVec3 v) { run("weapon.spawn_projectile", {{"weapon", weapon}, {"at", {{"right_m", at.x}, {"up_m", at.y}, {"fwd_m", -at.z}}}, {"velocity", {{"right_mps", v.x}, {"up_mps", v.y}, {"fwd_mps", -v.z}}}}); }
    void ticks(int n) { for (int i = 0; i < n; ++i) loop.tick_once(); }
    template <class T> const T& get(const std::string& path) { const T* p = world.get<T>(world.id_of(path)); REQUIRE(p); return *p; }
    void no_shield(u64 id) { Shield& s = *world.find_part<Shield>(id); s.strength = s.fore = s.aft = s.port = s.starboard = s.dorsal = s.ventral = 0; }
};

}  // namespace

TEST_CASE("a shot keeps the speed of the ship that fires it") {
    Range r;
    const u64 a = r.ship("x_wing_t65b", "a", "rebel", {}, {400, 0, 0});
    r.coast(a);
    r.run("weapon.set_adjust", {{"ship", "/ships/a"}, {"on", false}});
    r.world.find_part<FireControl>(a)->convergence_m = 1e5;
    r.run("weapon.fire", {{"ship", "/ships/a"}});
    r.ticks(30);
    REQUIRE(r.world.shots.size() >= 7);
    DVec3 mean;
    for (const Shot& s : r.world.shots) mean = mean + s.velocity_mps * (1.0 / double(r.world.shots.size()));
    CHECK(mean.x == doctest::Approx(400).epsilon(0.01));  // sideways speed of the ship
    CHECK(-mean.z == doctest::Approx(1500).epsilon(0.001));
    // 4 barrels, 4 shots a second each.
    r.ticks(90);
    CHECK(r.get<FireControl>("/ships/a").shots == doctest::Approx(32).epsilon(0.05));
}

TEST_CASE("fast shots never slip through a thin wing, however fast the target moves and turns") {
    Range r;
    const u64 t = r.ship("tie_ln", "t", "empire", {}, {0, 0, 900});
    r.coast(t);
    int before = 0;
    for (int i = 0; i < 40; ++i) {  // straight at the wing panel, 0.3 m thick, from the side at 5 km/s
        r.world.find_part<Hull>(t)->structure = 140;
        const DVec3 at = r.get<Transform>("/ships/t").pos_m;
        r.shot("autocannon_ap", at + DVec3{300, 0.5, 900 * 0.06 + 0.01 * i}, {-5000, 0, 0});
        r.ticks(6);
        for (const auto& e : r.access.events()) before += e.type == "weapon.hit" && e.tick + 6 >= r.world.tick;
        for (const u64 p : r.world.children(t)) if (Zone* z = r.world.find_part<Zone>(p)) z->structure = z->structure_max;
    }
    CHECK(before >= 40);
    CHECK(r.world.shots.empty());
}

TEST_CASE("each damage type does its own kind of harm") {
    struct After { double nose, whole, heat, armour; };
    auto fire = [](const char* weapon, int count) {
        Range r;
        const u64 t = r.ship("x_wing_t65b", "t", "empire", {});
        r.coast(t);
        r.no_shield(t);
        for (int i = 0; i < count; ++i) { r.shot(weapon, {0.1, 0, -200}, {0, 0, 1500}); r.ticks(12); }
        const Zone& z = r.get<Zone>("/ships/t/zones/nose");
        return After{z.structure_max - z.structure, r.get<Hull>("/ships/t").structure_max - r.get<Hull>("/ships/t").structure, z.temperature_k, z.armour_mm};
    };
    const After laser = fire("fighter_laser", 1), plasma = fire("plasma_cannon", 3), ap = fire("autocannon_ap", 1), aphe = fire("autocannon_aphe", 1), he = fire("cannon_he", 1);
    MESSAGE("damage to the nose and in all: laser ", laser.nose, " ", laser.whole, ", plasma x3 ", plasma.nose, " ", plasma.whole, ", piercing ", ap.nose, " ", ap.whole, ", piercing and explosive ", aphe.nose, " ", aphe.whole, ", explosive ", he.nose, " ", he.whole);
    MESSAGE("plate after plasma x3: ", plasma.heat, " K, ", plasma.armour, " of 5 mm");
    CHECK(laser.whole == doctest::Approx(6 * 0.8).epsilon(0.05));   // 3 m of a 4.5 m nose: all of it stays inside
    CHECK(laser.heat > 330);
    CHECK(plasma.heat > 900);                                 // glows, and the plate has thinned
    CHECK(plasma.armour < 5);
    CHECK(ap.whole > ap.nose + 1);                            // goes on into the next zones
    CHECK(ap.heat == 300);
    CHECK(aphe.whole == doctest::Approx(17 * 0.8 * 1.1).epsilon(0.1));    // 5 on the way in, 12 bursting inside
    CHECK(he.whole > 8);
    CHECK(he.whole < 33);
}

TEST_CASE("armour stops light guns, a shallow hit glances off, and shields take the first hits") {
    Range r;
    const u64 d = r.ship("isd_imperial_1", "d", "empire", {});
    r.coast(d);
    r.no_shield(d);
    r.shot("autocannon_ap", {150, 400, 300}, {0, -2000, 0});  // 70 mm against 500 mm
    r.ticks(30);
    const double lost = r.get<Hull>("/ships/d").structure_max - r.get<Hull>("/ships/d").structure;
    MESSAGE("autocannon on a Star Destroyer: ", lost);
    CHECK(lost > 0);
    CHECK(lost < 1);
    // Along the top of the hull, a few degrees down.
    const u64 x = r.ship("isd_imperial_1", "x", "empire", {5000, 0, 0});
    r.coast(x);
    r.no_shield(x);
    r.shot("autocannon_ap", {5060, 53, -1100}, {0, -60, 2000});
    bool glanced = false;
    for (int i = 0; i < 60; ++i) { r.ticks(1); for (const Flash& f : r.world.flashes) glanced |= f.kind == Flash::Ricochet; }
    CHECK(glanced);

    const u64 s = r.ship("x_wing_t65b", "s", "empire", {-5000, 0, 0});
    r.coast(s);
    r.shot("fighter_laser", {-5000, 0, -300}, {0, 0, 1500});
    r.ticks(30);
    CHECK(r.get<Shield>("/ships/s").fore == doctest::Approx(80 - 12.5).epsilon(0.002));  // 10 x 1.25 for plasma
    CHECK(r.get<Hull>("/ships/s").structure == r.get<Hull>("/ships/s").structure_max);
}

TEST_CASE("the search tree of a hull finds the same hit as trying every triangle") {
    const CatalogLoad load = load_catalog(project_root() / "data", Catalog{});
    int hits = 0;
    for (const auto& [id, type] : load.catalog->ships)
        for (u32 i = 0; i < 300; ++i) {
            auto dice = [&](u32 n) { return random_unit(7, i, Stream::Spread, 0, n) * 2 - 1; };
            const double r = type.radius_m;
            const DVec3 from{dice(0) * r * 1.5, dice(1) * r, dice(2) * r * 1.5}, to{dice(3) * r, dice(4) * r * 0.5, dice(5) * r};
            double first = 2;
            for (const auto& t : type.shape.triangles()) {
                const DVec3 d = to - from, a = to_double(t.a), e1 = to_double(t.b) - a, e2 = to_double(t.c) - a, p = cross(d, e2), s = from - a, q = cross(s, e1);
                const double det = dot(e1, p), u = dot(s, p) / det, v = dot(d, q) / det, when = dot(e2, q) / det;
                if (std::abs(det) > 1e-12 && u >= 0 && v >= 0 && u + v <= 1 && when >= 0 && when <= 1) first = std::min(first, when);
            }
            const auto hit = type.shape.first(from, to);
            CHECK_MESSAGE(hit.has_value() == (first <= 1), id);
            if (hit && first <= 1) { ++hits; CHECK(hit->when == doctest::Approx(first).epsilon(1e-6)); }
        }
    CHECK(hits > 300);
}

TEST_CASE("the solid shape of every ship lies close to its model") {
    const CatalogLoad load = load_catalog(project_root() / "data", Catalog{});
    for (const auto& [id, t] : load.catalog->ships) {
        REQUIRE_MESSAGE(t.fit.is_object(), id);
        const double allowed = std::max(0.25, t.length_m * 0.006);  // for 95 of 100 looks at the ship, from every side
        MESSAGE(id, ": ", t.bodies.size(), " bodies, model to shape ", t.fit["model"].dump(), ", shape to model ", t.fit["shape"].dump());
        CHECK(t.fit["model"]["p95_m"].get<double>() < allowed);
        // The model stores its zones by number, in the order the game knows them: the bodies come in that order too.
        CHECK(std::ranges::is_sorted(t.bodies, {}, &SolidBody::zone));
        CHECK(t.fit["shape"]["p95_m"].get<double>() < allowed);
    }
}

TEST_CASE("empty space beside a slanted hull is empty: no hits and no bumps") {
    Range r;
    const u64 d = r.ship("isd_imperial_1", "d", "empire", {});
    r.coast(d);
    r.no_shield(d);
    // Inside the box of the zone shoulder_deck_s, 40 m above the wedge.
    const u64 x = r.ship("x_wing_t65b", "x", "rebel", {240, 62, -440});
    r.coast(x);
    r.shot("autocannon_ap", {270, 60, -700}, {0, 0, 1200});
    r.ticks(20);
    CHECK(r.get<Hull>("/ships/d").structure == r.get<Hull>("/ships/d").structure_max);
    CHECK(length(r.get<RigidBody>("/ships/x").velocity_mps) < 0.01);
}

TEST_CASE("a turret is a part of its own: it can be shot off, and then no longer shields the hull below it") {
    Range r;
    const u64 d = r.ship("isd_imperial_1", "d", "empire", {});
    r.coast(d);
    r.no_shield(d);
    const auto& t = r.get<Turret>("/ships/d/turrets/heavy_dual_01");
    const DVec3 at = to_double(t.pos_m), above = at + to_double(t.up) * 300, down = to_double(t.up) * -1500;
    const float hull = r.get<Hull>("/ships/d").structure;
    r.shot("autocannon_ap", above, down);
    r.ticks(20);
    CHECK(r.get<Turret>("/ships/d/turrets/heavy_dual_01").health_frac < 1);
    CHECK(r.get<Turret>("/ships/d/turrets/heavy_dual_02").health_frac == 1);
    CHECK(r.get<Hull>("/ships/d").structure == hull);
    r.run("damage.set_component", {{"ship", "/ships/d"}, {"component", "heavy_dual_01"}, {"health_frac", 0.0001}});
    r.shot("autocannon_ap", above, down);
    r.ticks(20);
    CHECK(r.get<Turret>("/ships/d/turrets/heavy_dual_01").health_frac == 0);
    r.shot("autocannon_aphe", above, down);
    r.ticks(20);
    CHECK(r.get<Hull>("/ships/d").structure < hull);
    // When the hull under it is gutted, everything standing on it goes too.
    u32 before = 0, after = 0;
    for (const u64 p : r.world.children(d)) if (const Turret* u = r.world.get<Turret>(p)) before += u->health_frac > 0;
    for (const u64 p : r.world.children(d)) if (r.world.get<Name>(p)->id == "side_deck_fore_s") { Zone& z = *r.world.find_part<Zone>(p); z.structure = 0.01f; z.armour_mm = 0; }
    r.shot("autocannon_aphe", {190, 300, -250}, {0, -1500, 0});
    r.ticks(20);
    for (const u64 p : r.world.children(d)) if (const Turret* u = r.world.get<Turret>(p)) after += u->health_frac > 0;
    MESSAGE("turrets standing: ", before, " then ", after);
    CHECK(before == 134);
    CHECK(after < before);
    r.run("damage.repair", {{"ship", "/ships/d"}});
    u32 again = 0;
    for (const u64 p : r.world.children(d)) if (const Turret* u = r.world.get<Turret>(p)) again += u->health_frac == 1;
    CHECK(again == 135);
}

TEST_CASE("a flak shell bursts in front of its target and throws a cone forwards") {
    Range r;
    const u64 t = r.ship("tie_ln", "t", "empire", {});
    const u64 behind = r.ship("tie_ln", "u", "empire", {0, 0, -60});  // on the side the shell comes from, off its path
    r.coast(t);
    r.coast(behind);
    r.run("ship.set_kinematics", {{"ship", "/ships/u"}, {"at", {{"right_m", 60}, {"fwd_m", 60}}}});
    r.shot("flak_gun", {2, 1, -500}, {0, 0, 1200});  // would pass close by
    DVec3 at{};
    for (int i = 0; i < 40; ++i) { r.ticks(1); for (const Flash& f : r.world.flashes) if (f.kind == Flash::Cone) at = f.at; }
    MESSAGE("burst ", -at.z, " m in front; target has ", r.get<Hull>("/ships/t").structure, " of 140 left");
    CHECK(-at.z > 15);
    CHECK(-at.z < 40);
    CHECK(r.get<Hull>("/ships/t").structure < 139);
    CHECK(r.get<Hull>("/ships/u").structure == 140);
}

TEST_CASE("fire adjustment predicts where a target can be, not where it will be") {
    const CatalogLoad load = load_catalog(project_root() / "data", Catalog{});
    const WeaponType& laser = *load.catalog->weapon("fighter_laser");
    const WeaponRules& rules = load.catalog->rules;
    Track k;
    k.to_target = {0, 0, -1000};
    k.velocity = {200, 0, 0};
    k.target_size = {6.7, 8.8, 7.2};
    k.target_rot = {};
    k.track_s = 100;
    const Prediction calm = predict(k, laser, rules);  // no way to accelerate: only the sensors can be wrong
    // 1000 m at 1500 m/s, plus the way the target moves meanwhile: t = 1000 / sqrt(1500^2 - 200^2).
    CHECK(calm.flight_s == doctest::Approx(1000 / std::sqrt(1500.0 * 1500 - 200 * 200)).epsilon(1e-4));
    CHECK(calm.at.x == doctest::Approx(200 * calm.flight_s).epsilon(1e-6));
    Track able = k;
    able.reach_mps2 = {35, 90, 70};
    const Prediction could = predict(able, laser, rules);
    Track busy = able;
    busy.accel = {0, 80, 0};
    const Prediction jinking = predict(busy, laser, rules);
    Track far = able;
    far.to_target = {0, 0, -2500};
    const Prediction away = predict(far, laser, rules);
    Track slow_look = able;
    slow_look.track_s = 0;
    MESSAGE("chance per shot: helpless ", calm.chance, ", calm ", could.chance, ", jinking ", jinking.chance, ", 2.5 km ", away.chance, ", just found ", predict(slow_look, laser, rules).chance);
    CHECK(calm.chance > could.chance);
    CHECK(could.chance > jinking.chance);
    CHECK(could.chance > away.chance * 2);
    CHECK(could.chance > predict(slow_look, laser, rules).chance);
    CHECK(jinking.uu > jinking.rr);  // a TIE pushes hardest upwards, so the area is taller than wide
    CHECK(predict(able, *load.catalog->weapon("plasma_cannon"), rules).chance < could.chance);  // slower shot, more time to move
}

TEST_CASE("the predicted chance matches what happens, and the pilot still has to aim") {
    struct Tally { double hits{}, shots{}, said{}; double rate() const { return hits / shots; } };
    // The nose is held on the lead point while the target flies past, and the target is kept whole.
    auto duel = [](bool adjust, float astray_deg, DVec3 from, DVec3 velocity) {
        Range r;
        const u64 a = r.ship("x_wing_t65b", "a", "rebel", {}), t = r.ship("tie_ln", "t", "empire", from, velocity);
        r.coast(a);
        r.coast(t);
        r.world.find_part<FireControl>(a)->adjust = adjust;
        Tally sum;
        int ticks = 0;
        for (int i = 0; i < 300; ++i) {
            const auto& f = r.get<FireControl>("/ships/a");
            const Vec3 p = f.solved ? f.lead : to_float(r.get<Transform>("/ships/t").pos_m);
            r.world.find_part<Transform>(a)->rot = from_yaw_pitch_roll(float(std::atan2(p.x, -p.z) * kDeg) + astray_deg, float(std::atan2(p.y, std::hypot(p.x, p.z)) * kDeg), 0);
            for (const u64 z : r.world.children(t)) if (Zone* one = r.world.find_part<Zone>(z)) { one->structure = one->structure_max; one->temperature_k = 300; }
            r.world.find_part<Hull>(t)->structure = 140;
            r.world.find_part<FireControl>(a)->firing = i >= 60 && i < 240;
            r.ticks(1);
            if (i >= 60 && i < 240) { sum.said += r.get<FireControl>("/ships/a").chance; ++ticks; }
        }
        sum.hits = r.get<FireControl>("/ships/a").hits;
        sum.shots = r.get<FireControl>("/ships/a").shots;
        sum.said *= sum.shots / ticks;
        return sum;
    };
    auto many = [&](bool adjust, float astray_deg) {  // crossing, slanting, climbing, coming and going, near and far
        Tally all;
        for (const double range : {500.0, 800.0, 1200.0})
            for (const DVec3 v : {DVec3{120, 0, 0}, DVec3{80, 20, 80}, DVec3{-60, 60, -60}, DVec3{0, 100, 30}, DVec3{20, 0, 110}, DVec3{-90, -40, 0}}) {
                const Tally one = duel(adjust, astray_deg, {-v.x * 2.5, -v.y * 2.5, -range}, v);
                if (adjust && !astray_deg) MESSAGE("range ", range, " velocity ", v.x, " ", v.y, " ", v.z, ": hit ", one.rate(), ", said ", one.said / one.shots);
                all.hits += one.hits;
                all.shots += one.shots;
                all.said += one.said;
            }
        all.said /= all.shots;
        return std::pair{all.rate(), all.said};
    };
    const auto on = many(true, 0), off = many(false, 0), astray = many(true, 12);
    MESSAGE("hits per shot: adjusted ", on.first, " (said ", on.second, "), straight ahead ", off.first, ", aimed 12 degrees off ", astray.first);
    CHECK(on.first == doctest::Approx(on.second).epsilon(0.15));
    CHECK(on.first > off.first);
    CHECK(astray.first < 0.02);
}

TEST_CASE("a fight can be saved, restored and repeated bit for bit with 1 and 12 workers") {
    auto fight = [](u32 workers, bool restore) {
        Jobs jobs(workers);
        Range r(jobs);
        r.ship("x_wing_t65b", "a", "rebel", {});
        for (int i = 0; i < 6; ++i) r.ship("tie_ln", std::format("t{}", i).c_str(), "empire", {i * 12.0 - 30, i * 4.0, -700}, {60, 0, 0});
        r.run("weapon.select", {{"ship", "/ships/a"}, {"weapon", "flak_gun"}});
        r.run("weapon.fire", {{"ship", "/ships/a"}});
        r.ticks(100);
        if (restore) { const std::string saved = r.world.save_bytes(); const Json text = r.world.save(); REQUIRE(!r.world.load_bytes(saved)); const u64 h = r.world.hash().total; REQUIRE(!r.world.load(text)); CHECK(r.world.hash().total == h); }
        r.ticks(120);
        CHECK(r.get<FireControl>("/ships/a").hits > 0);
        return r.world.hash().total;
    };
    const u64 one = fight(1, false);
    CHECK(fight(12, false) == one);
    CHECK(fight(12, true) == one);
}

TEST_CASE("5,000 shots among 100 ships stay cheap") {
    Range r;
    for (int i = 0; i < 100; ++i) r.ship("tie_ln", std::format("t{}", i).c_str(), "empire", {(i % 10) * 60.0, (i / 10) * 60.0, 0});
    const u32 code = r.world.catalog->weapon("fighter_laser")->code;
    for (int i = 0; i < 5000; ++i) r.world.launch({0, {}, code, 0, 600, {(i % 97) * 6.0, (i % 83) * 7.0, -2000.0 - i * 0.1}, {0, 0, 300}});
    const double from = seconds_since_start();
    r.ticks(60);
    const double ms = (seconds_since_start() - from) * 1000 / 60;
    MESSAGE("5,000 shots and 100 ships: ", ms, " ms a tick");
    CHECK(ms < (std::string_view(SSG_PRESET) == "debug" ? 60 : 6));
}
