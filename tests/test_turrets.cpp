// Turrets that aim, a locked target, and shields that tear where they are hit.
#include "access/loop.h"
#include "sim/weapons.h"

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
    size_t holes(u64 id) { size_t n = 0; for (const NetCell& c : world.net) n += c.ship.id == id && !c.solid; return n; }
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
    for (const char* type : {"isd_imperial_1", "lunar_cruiser", "sword_frigate", "cr90_corvette", "venator", "mc_cruiser", "vsd_victory_1"}) {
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
    CHECK(led > 0.03);  // turrets scatter widely on purpose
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
    d.run("weapon.set_self_choose", {{"ship", "/ships/d"}, {"mode", "all"}});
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
    CHECK(scattered.hurt < 0.02f * small.hurt);
}

TEST_CASE("a fighter can open a hole in a Star Destroyer's shield; it keeps its size under fire and closes after it") {
    Deck d;
    const u64 s = d.ship("isd_imperial_1", "d", "empire", {});
    // Four lasers, 16 bolts a second, within 2 m.
    int opened = -1;
    double early = 0, late = 0;
    size_t fewest = 999;
    for (int tick = 0; tick < 60 * 40; ++tick) {
        if (tick % 4 == 0) {
            const double u = random_unit(5, u64(tick), Stream::Spread, 0, 0) - 0.5, v = random_unit(5, u64(tick), Stream::Spread, 0, 1) - 0.5;
            d.shot("fighter_laser", {200 + 4 * u, 300, 100 + 4 * v}, {0, -1500, 0});
        }
        d.ticks(1);
        if (opened < 0 && d.holes(s)) opened = tick;
        if (tick >= 300 && tick < 600) early += double(d.holes(s)) / 300;
        if (tick >= 1800) late += double(d.holes(s)) / 600;
        if (tick >= 300) fewest = std::min(fewest, d.holes(s));
    }
    MESSAGE("one patch is ", d.cell(s), " m wide; open after ", opened / 60.0, " s; holes after 5 to 10 s ", early, ", after 30 to 40 s ", late, ", never below ", fewest);
    REQUIRE(opened > 0);
    CHECK(opened < 60 * 8);
    CHECK(fewest >= 1);          // never closes under fire
    CHECK(late > 0.7 * early);   // keeps its size, or spreads a little
    CHECK(late < 4 * early);     // and does not run away
    const float side = d.world.get<Shield>(s)->dorsal;
    int n = 0;
    while (d.holes(s) && n < 60 * 120) { d.ticks(1); ++n; }
    MESSAGE("closed ", n / 60.0, " s after the last shot; that side had ", side);
    CHECK(d.holes(s) == 0);
}

TEST_CASE("a patch grows faster the more neighbours hold, counts as a hole until it is a fifth grown, and then holds only what it has") {
    Deck d;
    const u64 s = d.ship("isd_imperial_1", "d", "empire", {});
    const float cell = d.cell(s), hull = d.world.get<Hull>(s)->structure;
    for (int i = 0; i < 4; ++i) { d.shot("turbolaser_heavy", {200, 600, 100}, {0, -3000, 0}); d.ticks(3); }
    d.ticks(20);
    REQUIRE(d.holes(s) > 50);
    std::array<float, 7> least, most;
    least.fill(9); most.fill(0);
    const std::vector<NetCell> before = d.world.net;
    d.ticks(6);
    for (const NetCell& c : before) {
        if (c.whole > 0.9f) continue;
        size_t held = 0;
        for (const auto& w : kNetWays) { const auto n = std::ranges::find_if(before, [&](const NetCell& o) { return o.side == c.side && o.q == c.q + w[0] && o.r == c.r + w[1]; }); held += n == before.end() || n->solid; }
        const NetCell* now = d.world.patch(s, c.side, c.q, c.r);
        if (!now) continue;
        least[held] = std::min(least[held], now->whole - c.whole);
        most[held] = std::max(most[held], now->whole - c.whole);
    }
    float last = -1;
    std::string said;
    for (size_t i = 0; i < 7; ++i) {
        if (least[i] > 8) continue;
        said += std::format("{} hold: {:.2f} % a second; ", i, least[i] * 1000);
        CHECK(least[i] > last);
        last = most[i];
    }
    MESSAGE(said);
    // One patch by itself, in the middle of the hole.
    const auto middle = std::ranges::min_element(d.world.net, {}, [](const NetCell& c) { return std::pair(c.whole, std::hypot(c.at.x - 200, c.at.z - 100)); });
    const Vec3 at = middle->at;
    const auto key = std::tuple(middle->side, middle->q, middle->r);
    auto mine = [&] { return const_cast<NetCell*>(d.world.patch(s, std::get<0>(key), std::get<1>(key), std::get<2>(key))); };
    auto fire = [&] {
        const float energy = d.world.get<Shield>(s)->dorsal;
        d.shot("turbolaser_medium", {at.x, at.y + 40, at.z}, {0, -3000, 0});
        d.ticks(3);
        return energy - d.world.get<Shield>(s)->dorsal;
    };
    mine()->whole = 0.15f;
    CHECK(fire() < 5);            // still a hole: the shield takes nothing
    CHECK_FALSE(mine()->solid);
    mine()->whole = 0.21f;
    mine()->solid = true;
    const float taken = fire(), all = 2.5f * 0.8660254f * cell * cell;
    MESSAGE("a patch a fifth grown takes ", taken, " of a bolt of 350; a whole one holds ", all);
    CHECK(taken > 1);
    CHECK(taken < 0.5f * all);
    CHECK_FALSE(mine()->solid);
    CHECK(d.world.get<Hull>(s)->structure < hull);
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

TEST_CASE("layers of a shield: a shot breaks one, a warhead made for it goes through more, and each heals by itself") {
    auto after = [](u32 layers, u32 breaks, int shots) {
        Deck d;
        auto rules = std::make_shared<Catalog>(*d.world.catalog);
        rules->ships.at("isd_imperial_1").shield.layers = layers;
        rules->weapons.at("turbolaser_heavy").layers = breaks;
        d.world.catalog = rules;
        const u64 s = d.ship("isd_imperial_1", "d", "empire", {});
        const float hull = d.world.get<Hull>(s)->structure;
        for (int i = 0; i < shots; ++i) { d.shot("turbolaser_heavy", {200, 600, 100}, {0, -3000, 0}); d.ticks(3); }
        d.ticks(15);
        std::array<size_t, 4> holes{};
        for (const NetCell& c : d.world.net) holes[size_t(c.layer)] += c.ship.id == s && !c.solid;
        const float lost = hull - d.world.get<Hull>(s)->structure;
        // Left alone, all of them close, the inner ones too.
        int n = 0;
        while (d.holes(s) && n < 60 * 120) { d.ticks(1); ++n; }
        CHECK(d.holes(s) == 0);
        return std::pair{holes, lost};
    };
    const auto [one, one_lost] = after(3, 1, 1);
    CHECK(one[0] > 5);
    CHECK(one[1] == 0);  // however large the hole is, the next layer is whole
    const auto [two, two_lost] = after(3, 1, 2);
    CHECK(two[1] > 5);
    CHECK(two[2] == 0);
    CHECK(two_lost == 0);
    const auto [deep, deep_lost] = after(3, 3, 1);  // breaks three with one shot; the last one still holds it
    MESSAGE("one bolt opens ", one[0], ", ", one[1], ", ", one[2], " patches; two bolts ", two[0], ", ", two[1], ", ", two[2], "; one that goes through three layers ", deep[0], ", ", deep[1], ", ", deep[2]);
    CHECK(deep[0] > 5);
    CHECK(deep[1] > 5);
    CHECK(deep[2] > 5);
    CHECK(deep_lost == 0);
    const float thin = after(1, 1, 6).second, thick = after(3, 1, 6).second;
    MESSAGE("six bolts on one spot: hull lost ", thin, " behind one layer, ", thick, " behind three");
    CHECK(thin > 1.5f * thick);
}

TEST_CASE("steady fire finds the range: small guns in seconds, heavy ones slowly, each turret by itself") {
    Deck d;
    const u64 s = d.ship("isd_imperial_1", "d", "empire", {}), foe = d.ship("isd_imperial_1", "foe", "rebel", {0, 900, -5000});
    d.run("weapon.set_self_choose", {{"ship", "/ships/d"}, {"mode", "all"}});
    auto found = [&](const char* weapon) { float sum = 0; int n = 0; d.each(s, [&](const Turret& t, const auto&, const TurretKind& k, const auto&) { if (k.weapon == weapon && t.target.id == foe && t.state == TurretState::OnTarget) { sum += t.ranged; ++n; } }); return n ? sum / float(n) : 0.f; };
    std::string said;
    float small = 0, heavy = 0, later = 0;
    for (int sec = 0; sec < 60; sec += 10) {
        d.ticks(600);
        said += std::format("{} s: battery {:.2f}, medium {:.2f}, heavy {:.2f}; ", sec + 10, found("turbolaser_battery"), found("turbolaser_medium"), found("turbolaser_heavy"));
        if (sec == 10) { small = found("turbolaser_battery"); heavy = found("turbolaser_heavy"); }
        else if (sec > 10) later = std::max(later, found("turbolaser_heavy"));
    }
    MESSAGE(said);
    CHECK(small > 0.8f);
    CHECK(heavy > 0.05f);
    CHECK(heavy < 0.7f * small);
    CHECK(later > heavy);  // it falls again whenever they take another section
    d.run("weapon.set_self_choose", {{"ship", "/ships/d"}, {"mode", "off"}});
    const float before = d.world.get<Turret>(d.world.id_of("/ships/d/turrets/heavy_dual_01"))->ranged;
    d.ticks(60 * 20);  // and it is forgotten when the guns are silent
    CHECK(d.world.get<Turret>(d.world.id_of("/ships/d/turrets/heavy_dual_01"))->ranged < 0.45f * std::max(0.01f, before));
}

TEST_CASE("batteries agree on a section of a great ship, a few sections at a time, and like the ones that are hurt") {
    Deck d;
    const u64 s = d.ship("isd_imperial_1", "d", "empire", {}), foe = d.ship("isd_imperial_1", "foe", "rebel", {0, 900, -5000}, {}, 90);
    d.run("weapon.set_self_choose", {{"ship", "/ships/d"}, {"mode", "all"}});
    auto sections = [&] { std::map<i32, int> on; d.each(s, [&](const Turret& t, const auto&, const auto&, const auto&) { if (t.target.id == foe && t.section >= 0) ++on[t.section]; }); return on; };
    d.ticks(60 * 8);
    const auto on = sections();
    int all = 0, most = 0;
    for (const auto& [z, n] : on) { all += n; most = std::max(most, n); }
    MESSAGE(all, " turrets on ", on.size(), " sections, ", most, " on the busiest");
    CHECK(all > 60);
    CHECK(on.size() >= 2);   // not all of them on one spot
    CHECK(on.size() <= 8);   // and not all over the ship
    std::map<u32, std::set<i32>> by_battery;
    std::map<u32, int> size;
    d.each(s, [&](const Turret& t, const TurretType& u, const auto&, const auto&) { ++size[u.battery]; if (t.target.id == foe && t.section >= 0) by_battery[u.battery].insert(t.section); });
    int split = 0;
    for (const auto& [b, z] : by_battery) split += z.size() > 1;
    for (const auto& [b, n] : size) CHECK(n <= 6);
    CHECK(split * 4 <= int(by_battery.size()));
}
TEST_CASE("up close, turrets hit the spot under the reticle, whoever is locked and wherever the middle of the ship is") {
    for (const char* type : {"isd_imperial_1", "mc_cruiser", "cr90_corvette", "venator"}) for (const double speed : {0.0, 150.0}) for (const bool other : {false, true}) {
        CAPTURE(std::string(type)); CAPTURE(speed); CAPTURE(other);
        Deck d;
        const u64 s = d.ship(type, "s", "empire", {}), t = d.ship("mc_cruiser", "t", "rebel", {0, 1200, -1500}, {speed, 0, 0}, 90);
        if (other) { d.ship("cr90_corvette", "far", "rebel", {3000, 1000, -5000}, {-300, 0, 0}); d.run("weapon.set_target", {{"ship", "/ships/s"}, {"target", "/ships/far"}}); }
        const Vec3 bow{0, 0, -480};
        d.run("weapon.aim", {{"ship", "/ships/s"}, {"on", "/ships/t"}, {"point", {{"fwd_m", 480}}}});  // once: it stays there by itself
        d.ticks(480);
        const FireControl& f = *d.world.get<FireControl>(s);
        CHECK(d.world.path_of(f.target.id) == (other ? "/ships/far" : "/ships/t"));
        const Transform& at = *d.world.get<Transform>(t);
        const DVec3 spot = at.pos_m + to_double(rotate(at.rot, bow)) - d.world.get<Transform>(s)->pos_m;
        CHECK(length(to_double(f.look) - spot) < 0.01);
        double worst = 0;
        int n = 0, resting = 0;
        d.each(s, [&](const Turret& u, const TurretType&, const TurretKind& k, const ShipType&) {
            if (u.state != TurretState::OnTarget || k.weapon.empty()) return;
            const double fast = d.world.catalog->weapon(k.weapon)->speed_mps;
            const DQuat turn = normalized(to_double(turret_rotation(u.up, u.turn_deg)));
            const DVec3 from = to_double(u.pos_m) + rotate(turn, to_double(k.pivot)), way = rotate(turn, rotate(rotation({u.raise_deg / kDeg, 0, 0}), DVec3{0, 0, -1}));
            DVec3 want = spot - from;
            for (int i = 0; i < 4; ++i) want = spot - from + DVec3{speed * length(want) / fast, 0, 0};
            const double off = length(want - way * dot(want, way));
            if (speed == 0 && off > 2 && off < length(want) * std::sin(0.6 / kDeg)) { ++resting; return; }  // its barrels lie on the edge of a wall, less than the 0.6 degrees too high at which it still fires
            worst = std::max(worst, off);
            ++n;
        });
        MESSAGE(std::string(type), " at ", speed, " m/s", std::string(other ? ", another ship locked" : ""), ": ", n, " turrets, the worst points ", worst, " m beside the spot");
        CHECK(n > 0);
        CHECK(resting <= 1);
        CHECK(worst < (speed > 0 ? 20 : 2));  // on the move they trail a little, less than the 0.6 degrees at which they fire
    }
}
TEST_CASE("where a piece has broken off there is no hull left to hit, and no shield") {
    for (const auto& [type, zone] : {std::pair{"isd_imperial_1", "terrace_aft"}, {"isd_imperial_1", "mid_core_upper"}, {"mc_cruiser", "belly_fore"}, {"mc_cruiser", "bow_flank_p"}}) {
        CAPTURE(std::string(type)); CAPTURE(std::string(zone));
        Deck d;
        const u64 s = d.ship(type, "s", "a", {});
        const ShipType& t = d.world.catalog->ships.at(type);
        const ZoneBox& block = *std::ranges::find(t.zones, std::string(zone), &ZoneBox::id);
        auto rain = [&] {  // from all round, on the block and what is next to it
            for (int k = 0; k < 160; ++k) {
                const double a = k * 2.399963, up = 1 - (k + 0.5) * 2 / 160, r = std::sqrt(1 - up * up);
                const DVec3 way{r * std::cos(a), up, r * std::sin(a)}, to = to_double((block.low + block.high) * 0.5f) + DVec3{std::sin(k * 1.7) * t.width_m * 0.1, 0, std::sin(k * 0.77) * t.length_m * 0.1} + d.world.get<Transform>(s)->pos_m;
                d.shot("laser_battery", to + way * (t.radius_m * 0.6), way * -3600.0);
                if (k % 40 == 39) d.ticks(1);
            }
            d.ticks(16);
        };
        auto count = [&](bool astray) {
            const ZoneSet gone = d.world.get<Hull>(s)->lost();
            int n = 0;
            for (const NetCell& c : d.world.net) if (c.ship.id == s) {
                double here = 1e30, there = 1e30;
                for (size_t i = 0; i < t.zones.size(); ++i) { double& far = gone.has(u32(i)) ? there : here; far = std::min(far, distance_to_box(c.at, t.zones[i].low, t.zones[i].high)); }
                n += !astray || there < here;
            }
            return n;
        };
        rain();
        const int before = count(false);
        d.run("damage.detach_zone", {{"ship", "/ships/s"}, {"zone", zone}});
        d.ticks(3);
        CHECK(count(false) < before);
        CHECK(count(true) == 0);
        rain();  // hits nothing where there is nothing, and so grows no new patches there
        MESSAGE(std::string(type), " without ", std::string(zone), ": ", before, " worn patches before, ", count(false), " now, ", count(true), " of them where hull is gone");
        CHECK(count(true) <= 2);
    }
}

TEST_CASE("great ships are hardest where most fire lands, and gunners rather take a section that looks large") {
    Deck d;
    const u64 s = d.ship("isd_imperial_1", "s", "a", {});
    d.ship("mc_cruiser", "m", "b", {0, 0, -9000});
    d.ticks(2);
    auto holds = [&](const char* ship, const char* zone) { for (const ZoneBox& z : d.world.catalog->ships.at(ship).zones) if (z.id == zone) return z.structure; FAIL(zone); return 0.f; };
    for (const char* core : {"bridge", "tower_neck", "top_terrace", "terrace_front", "ridge_mid", "bow_ridge"}) { CAPTURE(core); CHECK(holds("isd_imperial_1", core) > 4 * holds("isd_imperial_1", "trench_mid_s")); }
    for (const char* core : {"bridge", "nose", "prow", "fore_core_upper", "mid_fore_core_upper", "aft_core_upper", "dorsal_fore", "belly_mid"}) { CAPTURE(core); CHECK(holds("mc_cruiser", core) > 1.8 * holds("mc_cruiser", "stern_wing_s")); }
    // From straight ahead, with everything whole.
    const ShipType& type = d.world.catalog->ships.at("isd_imperial_1");
    std::map<std::string, float> worth;
    Rig rig{s, d.world.find(s)};
    for (const u64 p : d.world.children(s)) if (d.world.get<Zone>(p)) rig.zones.push_back(d.world.find(p));
    for (const Section& q : sections_seen(d.world, rig, type, d.world.hull_state(d.world.find(s), type), {0, 0, -9000})) worth[type.zones[q.zone].id] = std::max(worth[type.zones[q.zone].id], q.worth);
    REQUIRE(worth["terrace_front"] > 0);
    REQUIRE(worth["dome_s"] > 0);
    CHECK(worth["terrace_front"] > worth["dome_s"]);
    CHECK(worth["terrace_front"] > worth["bridge"]);
}
