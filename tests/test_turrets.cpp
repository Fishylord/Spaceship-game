// Turrets that aim, a locked target, and shields that tear where they are hit.
#include "access/loop.h"

#include "tests/shared.h"

#include <doctest/doctest.h>

using namespace ssg;

namespace {

constexpr double kDeg = 180 / 3.14159265358979323846;

struct Deck {
    static Jobs& pool() { static Jobs j(12); return j; }
    World world{1};
    Access access{world, pool()};
    Loop loop{access};
    Deck() { world.catalog = ready_data(); for (const auto& e : access.reload_data().errors) FAIL_CHECK(e.message); }
    Json run(std::string cmd, Json args) {
        const Json r = access.run({{"cmd", cmd}, {"args", args}}, Caller::Test);
        REQUIRE_MESSAGE(r["ok"] == true, r.dump());
        return r["result"];
    }
    u64 ship(const char* type, const char* id, const char* side, DVec3 at, DVec3 v = {}, float yaw = 0) {
        run("ship.spawn", {{"type", type}, {"id", id}, {"side", side}, {"at", {{"right_m", at.x}, {"up_m", at.y}, {"fwd_m", -at.z}}}, {"velocity", {{"right_mps", v.x}, {"up_mps", v.y}, {"fwd_mps", -v.z}}}, {"face", {{"yaw_deg", yaw}}}});
        const u64 e = world.id_of(std::string("/ships/") + id);
        if (Helm* h = world.find_part<Helm>(e)) h->engaged = false;
        return e;
    }
    void aim(u64 id, DVec3 at) { run("weapon.aim", {{"ship", world.path_of(id)}, {"point", {{"right_m", at.x}, {"up_m", at.y}, {"fwd_m", -at.z}}}}); }
    void shot(const char* weapon, DVec3 at, DVec3 v) { run("weapon.spawn_projectile", {{"weapon", weapon}, {"at", {{"right_m", at.x}, {"up_m", at.y}, {"fwd_m", -at.z}}}, {"velocity", {{"right_mps", v.x}, {"up_mps", v.y}, {"fwd_mps", -v.z}}}}); }
    void ticks(int n) { for (int i = 0; i < n; ++i) loop.tick_once(); }
    const Turret& turret(u64 ship, const char* id) { const Turret* t = world.get<Turret>(world.id_of(world.path_of(ship) + "/turrets/" + id)); REQUIRE(t); return *t; }
    template <class F> void each(u64 ship, F f) {
        const ShipType& type = world.catalog->ships.at(world.get<Ship>(ship)->type);
        for (const u64 p : world.children(ship)) if (const Turret* t = world.get<Turret>(p)) f(*t, type.turrets[t->index], type.turret_kinds[type.turrets[t->index].kind], type);
    }
    float shield(u64 id) { const Shield& s = *world.get<Shield>(id); return s.fore + (s.facings > 1 ? s.aft + s.port + s.starboard + s.dorsal + s.ventral : 0); }
    size_t holes(u64 id) { size_t n = 0; for (const NetCell& c : world.net) n += c.ship.id == id && c.whole < 0.3f; return n; }
    float cell(u64 id) { return world.catalog->rules.net.cell_size(world.catalog->ships.at(world.get<Ship>(id)->type).radius_m); }
};

}  // namespace

TEST_CASE("a turret turns as fast as its motors allow and stops exactly on the mark") {
    Deck d;
    const u64 s = d.ship("isd_imperial_1", "d", "empire", {});
    const TurretKind& kind = d.world.catalog->ships.at("isd_imperial_1").turret_kinds[size_t(std::ranges::find(d.world.catalog->ships.at("isd_imperial_1").turret_kinds, "heavy_dual", &TurretKind::id) - d.world.catalog->ships.at("isd_imperial_1").turret_kinds.begin())];
    // Out to starboard first, then 90 degrees round to the front.
    d.aim(s, {20000, 4000, 700});
    d.ticks(900);
    const float from = d.turret(s, "heavy_dual_01").turn_deg;
    CHECK(d.turret(s, "heavy_dual_01").state == TurretState::OnTarget);
    d.aim(s, {500, 4000, -20000});
    int took = 0;
    float most = 0;
    while (took < 1200 && !(d.turret(s, "heavy_dual_01").state == TurretState::OnTarget && took > 5)) { d.ticks(1); ++took; most = std::max(most, std::abs(d.turret(s, "heavy_dual_01").turn_dps)); }
    const float turned = std::abs(std::remainder(d.turret(s, "heavy_dual_01").turn_deg - from, 360.f));
    const double expected = turned / kind.turn_dps + kind.turn_dps / kind.turn_dps2;
    MESSAGE("turned ", turned, " degrees in ", took / 60.0, " s, by hand ", expected);
    CHECK(took / 60.0 == doctest::Approx(expected).epsilon(0.06));
    CHECK(most <= kind.turn_dps * 1.001f);
    d.ticks(60);
    const float stood = d.turret(s, "heavy_dual_01").turn_deg;
    d.ticks(60);
    CHECK(d.turret(s, "heavy_dual_01").turn_deg == doctest::Approx(stood).epsilon(1e-4));
}

TEST_CASE("no turret ever hits its own ship, and no barrel passes through the hull") {
    for (const char* type : {"isd_imperial_1", "lunar_cruiser", "sword_frigate", "cr90_corvette"}) {
        CAPTURE(std::string(type));
        Deck d;
        const u64 s = d.ship(type, "s", "empire", {});
        d.run("weapon.set_adjust", {{"ship", "/ships/s"}, {"on", false}});
        d.run("weapon.fire", {{"ship", "/ships/s"}});
        const float hull = d.world.get<Hull>(s)->structure, shield = d.shield(s);
        int inside = 0, looks = 0, own = 0, blocked = 0, wide = 0;
        u32 before = 0;
        for (int way = 0; way < 14; ++way) {  // all round, up and down, with hard swings in between
            const double a = way * 2.399963, up = 1 - (way + 0.5) * 2 / 14, r = std::sqrt(1 - up * up);
            d.aim(s, DVec3{r * std::cos(a), up, r * std::sin(a)} * 4500.0);
            for (int i = 0; i < 50; ++i) {
                d.ticks(8);
                for (const Flash& f : d.world.flashes) own += f.ship == s && f.kind != Flash::Muzzle;
                d.each(s, [&](const Turret& t, const TurretType&, const TurretKind& k, const ShipType& ship) {
                    if ((t.index + u32(i)) % 5) return;
                    const DQuat house = to_double(turret_rotation(t.up, t.turn_deg)), tilt = rotation({t.raise_deg / kDeg, 0, 0});
                    const DVec3 pivot = to_double(t.pos_m) + rotate(house, to_double(k.pivot));
                    for (const Vec3& m : k.muzzles) { ++looks; const DVec3 side = rotate(house, DVec3{m.x, 0, 0}); inside += ship.shape.first(pivot + side, pivot + rotate(house, rotate(tilt, to_double(m - k.pivot)))).has_value(); }
                    blocked += t.state == TurretState::HullInTheWay;
                    wide += t.state == TurretState::OnTarget;
                });
            }
            CHECK(d.world.get<FireControl>(s)->shots > before);
            before = d.world.get<FireControl>(s)->shots;
        }
        MESSAGE(std::string(type), ": ", before, " shots, own hits ", own, "; ", inside, " of ", looks, " looks along a barrel met the hull; on target ", wide, ", blocked ", blocked);
        CHECK(own == 0);
        CHECK(d.world.get<Hull>(s)->structure == hull);
        CHECK(d.shield(s) == shield);
        CHECK(inside == 0);
        CHECK(blocked > 0);
        CHECK(wide > blocked / 4);
    }
}

TEST_CASE("turrets hold their mark while the ship turns, and lead a target that moves") {
    auto battle = [](bool adjust) {
        Deck d;
        const u64 s = d.ship("isd_imperial_1", "d", "empire", {}), t = d.ship("cr90_corvette", "t", "rebel", {-900, 900, -6000}, {300, 0, 0});
        d.run("weapon.set_adjust", {{"ship", "/ships/d"}, {"on", adjust}});
        d.world.find_part<RigidBody>(s)->turn_rate_radps = {0, float(1.0 / kDeg), 0};
        int on = 0, all = 0;
        for (int i = 0; i < 780; ++i) {
            d.aim(s, d.world.get<Transform>(t)->pos_m - d.world.get<Transform>(s)->pos_m);
            Hull& h = *d.world.find_part<Hull>(t);
            h.structure = h.structure_max;
            d.world.find_part<Shield>(t)->mend = true;
            for (float Shield::*f : {&Shield::fore, &Shield::aft, &Shield::port, &Shield::starboard, &Shield::dorsal, &Shield::ventral}) d.world.find_part<Shield>(t)->*f = 8000;
            d.world.find_part<FireControl>(s)->firing = i > 420;
            d.ticks(1);
            if (i > 420) d.each(s, [&](const Turret& u, const TurretType&, const TurretKind& k, const ShipType&) { if (k.id == "heavy_quad" || k.id == "medium") { on += u.state == TurretState::OnTarget; all += u.state != TurretState::HullInTheWay; } });
        }
        const FireControl& f = *d.world.get<FireControl>(s);
        return std::tuple{double(f.hits) / std::max(1u, f.shots), double(on) / std::max(1, all), f.shots};
    };
    const auto [led, held, shots] = battle(true);
    const auto [straight, held2, shots2] = battle(false);
    MESSAGE("hits per shot at 6 km across 300 m/s: with adjustment ", led, " of ", shots, ", without ", straight, " of ", shots2, "; on the mark ", held);
    CHECK(held > 0.9);
    CHECK(led > 0.05);
    CHECK(led > 4 * straight);
}

TEST_CASE("a locked target is kept when the ship points elsewhere, until it is let go or destroyed") {
    Deck d;
    const u64 s = d.ship("x_wing_t65b", "s", "rebel", {}), far = d.ship("tie_ln", "far", "empire", {500, 0, -900}), near = d.ship("tie_ln", "near", "empire", {0, 0, -700});
    d.ticks(30);
    CHECK(d.world.get<FireControl>(s)->target.id == near);
    d.run("weapon.set_target", {{"ship", "/ships/s"}, {"target", "/ships/far"}});
    d.ticks(60);
    CHECK(d.world.get<FireControl>(s)->target.id == far);
    CHECK(d.world.get<FireControl>(s)->solved);
    CHECK(d.world.get<FireControl>(s)->lead.x == doctest::Approx(500).epsilon(0.02));
    d.world.find_part<Transform>(s)->rot = from_yaw_pitch_roll(170, 0, 0);
    d.ticks(60);
    CHECK(d.world.get<FireControl>(s)->target.id == far);
    d.run("weapon.clear_target", {{"ship", "/ships/s"}});
    d.ticks(60);
    CHECK(d.world.get<FireControl>(s)->target.id == 0);
    d.run("weapon.set_target", {{"ship", "/ships/s"}, {"target", "/ships/far"}});
    d.run("ship.despawn", {{"ship", "/ships/far"}});
    d.ticks(2);
    CHECK_FALSE(d.world.get<FireControl>(s)->locked);
}

TEST_CASE("turrets that choose for themselves take what their side can reach") {
    Deck d;
    const u64 s = d.ship("isd_imperial_1", "d", "empire", {}), left = d.ship("cr90_corvette", "left", "rebel", {-4000, 300, 0}), right = d.ship("cr90_corvette", "right", "rebel", {4000, 300, 0});
    d.ship("tie_ln", "friend", "empire", {-1500, 500, 0});
    d.run("weapon.set_self_choose", {{"ship", "/ships/d"}, {"on", true}});
    d.ticks(400);
    int port = 0, starboard = 0, wrong = 0;
    d.each(s, [&](const Turret& t, const TurretType&, const TurretKind&, const ShipType&) {
        if (std::abs(t.pos_m.x) < 100) return;
        if (t.target.id == left) t.pos_m.x < 0 ? ++port : ++wrong;
        else if (t.target.id == right) t.pos_m.x > 0 ? ++starboard : ++wrong;
        else CHECK(t.target.id == 0);
    });
    MESSAGE("port ", port, ", starboard ", starboard, ", across the ship ", wrong);
    CHECK(port > 30);
    CHECK(starboard > 30);
    CHECK(wrong < 5);
    CHECK(d.world.get<FireControl>(s)->hits > 0);
}

TEST_CASE("a shield is a net: fire on one spot breaks through it, the same fire spread out drains it") {
    // Bolts on the deck of a Star Destroyer, all on one spot or all over it. The armour is looked at, not the energy.
    auto salvo = [](double wide, const char* weapon, int count) {
        Deck d;
        const u64 s = d.ship("isd_imperial_1", "d", "empire", {});
        const float hull = d.world.get<Hull>(s)->structure, full = d.shield(s);
        for (int i = 0; i < count; ++i) {
            const double u = random_unit(3, u64(i), Stream::Spread, 0, 0) - 0.5, v = random_unit(3, u64(i), Stream::Spread, 0, 1) - 0.5;
            d.shot(weapon, {200 + u * wide * 0.25, 600, 100 + v * wide}, {0, -3000, 0});
            d.ticks(4);
        }
        d.ticks(20);
        struct Out { float drained, hurt; size_t holes; } out{full - d.shield(s), hull - d.world.get<Hull>(s)->structure, d.holes(s)};
        return out;
    };
    const auto spot = salvo(5, "turbolaser_heavy", 40), spread = salvo(900, "turbolaser_heavy", 40);
    MESSAGE("heavy, one spot: drained ", spot.drained, ", hull lost ", spot.hurt, ", holes ", spot.holes, "; spread: drained ", spread.drained, ", hull lost ", spread.hurt, ", holes ", spread.holes);
    CHECK(spot.hurt > 0);
    CHECK(spread.hurt < 0.35f * spot.hurt);
    CHECK(spread.drained > 2 * spot.drained);
    CHECK(spread.holes > 4 * spot.holes);
    const auto small = salvo(5, "turbolaser_battery", 60), scattered = salvo(900, "turbolaser_battery", 60);
    MESSAGE("batteries, one spot: hull lost ", small.hurt, ", holes ", small.holes, "; spread: hull lost ", scattered.hurt, ", holes ", scattered.holes);
    CHECK(small.holes >= 1);
    CHECK(small.hurt > 0);
    CHECK(scattered.hurt == 0);
}

TEST_CASE("a fighter can open a hole in a Star Destroyer's shield; it keeps its size under fire and closes after it") {
    Deck d;
    const u64 s = d.ship("isd_imperial_1", "d", "empire", {});
    // Four lasers, 16 bolts a second, within 2 m.
    int opened = -1;
    size_t early = 0;
    for (int tick = 0; tick < 60 * 40; ++tick) {
        if (tick % 4 == 0) {
            const double u = random_unit(5, u64(tick), Stream::Spread, 0, 0) - 0.5, v = random_unit(5, u64(tick), Stream::Spread, 0, 1) - 0.5;
            d.shot("fighter_laser", {200 + 4 * u, 300, 100 + 4 * v}, {0, -1500, 0});
        }
        d.ticks(1);
        if (opened < 0 && d.holes(s)) opened = tick;
        if (opened >= 0 && tick == opened + 300) early = d.holes(s);
    }
    MESSAGE("one patch is ", d.cell(s), " m wide; open after ", opened / 60.0, " s; holes 5 s later ", early, ", after 40 s ", d.holes(s));
    REQUIRE(opened > 0);
    CHECK(opened < 60 * 8);
    CHECK(early >= 1);
    CHECK(d.holes(s) >= early);      // never closes under fire
    CHECK(d.holes(s) <= early + 6);  // and does not run away
    const float side = d.world.get<Shield>(s)->dorsal;
    int n = 0;
    while (d.holes(s) && n < 60 * 120) { d.ticks(1); ++n; if (n == 60 * 5) CHECK(d.holes(s) >= early); }
    MESSAGE("closed ", n / 60.0, " s after the last shot; that side had ", side);
    CHECK(d.holes(s) == 0);
}

TEST_CASE("a side of a shield recharges only after it has been left alone, whatever happens to the others") {
    Deck d;
    const u64 s = d.ship("isd_imperial_1", "d", "empire", {});
    Shield& sh = *d.world.find_part<Shield>(s);
    sh.dorsal = sh.ventral = 100000;
    auto hit = [&] { d.shot("turbolaser_battery", {200, 600, 100}, {0, -3000, 0}); };
    hit();
    d.ticks(30);
    const float dorsal = sh.dorsal, ventral = sh.ventral;
    CHECK(ventral > 100000);
    for (int i = 0; i < 20; ++i) { hit(); d.ticks(30); }
    CHECK(sh.dorsal < dorsal);
    CHECK(sh.ventral > ventral);
    const float low = sh.dorsal;
    d.ticks(int(60 * (sh.delay_s - 2)));
    CHECK(sh.dorsal <= low);
    d.ticks(60 * 4);
    CHECK(sh.dorsal > low);
}

TEST_CASE("a torn shield grows back from its rim, faster with energy than without, and survives saving") {
    auto heal = [](float left, bool through_file) {
        Deck d;
        const u64 s = d.ship("isd_imperial_1", "d", "empire", {});
        for (int i = 0; i < 6; ++i) { d.shot("turbolaser_heavy", {200, 600, 100}, {0, -3000, 0}); d.ticks(3); }
        d.ticks(20);
        Shield& sh = *d.world.find_part<Shield>(s);
        for (const auto f : Shield::kEnergy) sh.*f = sh.strength * left;
        sh.recharge_per_s = 0;
        sh.heat = 0;
        CHECK(d.holes(s) > 0);
        if (through_file) {
            const StateHash h = d.world.hash();
            World other(1), third(1);
            CHECK_FALSE(other.load(d.world.save()));
            CHECK_FALSE(third.load_bytes(d.world.save_bytes()));
            CHECK(other.hash().total == h.total);
            CHECK(third.hash().total == h.total);
        }
        int n = 0;
        while (d.holes(s) && n < 60 * 300) { d.ticks(1); ++n; }
        CHECK(sh.dorsal < sh.strength * left);  // healing costs energy
        return n / 60.0;
    };
    const double full = heal(1, true), low = heal(0.2f, false);
    MESSAGE("closes in ", full, " s with full energy, ", low, " s with a fifth");
    CHECK(full < low);
    CHECK(low < 250);
}
