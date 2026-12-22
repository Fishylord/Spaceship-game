// Duels between great ships, to see what a rule does to a whole fight. Not part of the checks: they take a minute.
//   tests.exe -tc="duel*" -ns
#define _CRT_SECURE_NO_WARNINGS
#include "access/loop.h"
#include "base/files.h"

#include "tests/shared.h"

#include <doctest/doctest.h>

#include <cstdlib>

using namespace ssg;

namespace {

struct Duel {
    std::string a, b;
    double gap = 9000;
    std::function<void(Catalog&)> change;
};
struct Report { double end_s = -1; std::string winner, line; };

Report fight(Jobs& jobs, const Duel& d, u64 seed, int seconds) {
    World world{seed};
    Access access(world, jobs);
    Loop loop(access);
    auto rules = std::make_shared<Catalog>(*ready_data());
    if (d.change) d.change(*rules);
    world.catalog = rules;
    (void)access.reload_data();
    world.catalog = rules;
    auto ship = [&](const std::string& type, const char* id, const char* side, double z, double yaw) {
        const Json r = access.run({{"cmd", "ship.spawn"}, {"args", {{"type", type}, {"id", id}, {"side", side}, {"stance", "hostile"}, {"at", {{"right_m", 0}, {"up_m", 0}, {"fwd_m", -z}}}, {"face", {{"yaw_deg", yaw}}}}}}, Caller::Test);
        REQUIRE_MESSAGE(r["ok"] == true, r.dump());
        return world.id_of(std::string("/ships/") + id);
    };
    const u64 id[2]{ship(d.a, "a", "one", d.gap / 2, 0), ship(d.b, "b", "two", -d.gap / 2, 180)};
    Report out;
    double stern[2]{}, seen[2]{}, ready[2]{}, found[2]{}, gap = 0;
    std::string curve;
    for (int t = 0; t < seconds * 60 && out.end_s < 0; ++t) {
        loop.tick_once();
        for (int i = 0; i < 2; ++i) {
            const Transform& me = *world.get<Transform>(id[i]), &foe = *world.get<Transform>(id[1 - i]);
            const DVec3 way = rotate(conjugate(normalized(to_double(me.rot))), normalized(foe.pos_m - me.pos_m));
            seen[i] += 1;
            stern[i] += way.z > 0.5;
            if (t % 60 == 0) {
                gap = length(foe.pos_m - me.pos_m);
                double n = 0, on = 0, sum = 0;
                for (const u64 p : world.children(id[i])) if (const Turret* u = world.get<Turret>(p); u && u->health_frac > 0) { ++n; if (u->state == TurretState::OnTarget) { ++on; sum += u->ranged; } }
                ready[i] += 60 * on / std::max(1.0, n);
                found[i] += 60 * sum / std::max(1.0, on);
            }
            if (world.get<Hull>(id[i])->destroyed) { out.end_s = t / 60.0; out.winner = i ? "a" : "b"; }
        }
        if (std::getenv("DUEL_TRACE") && t % 300 == 0) {
            std::string s = std::format("{:4} s", t / 60);
            for (int i = 0; i < 2; ++i) {
                const Transform& me = *world.get<Transform>(id[i]), &foe = *world.get<Transform>(id[1 - i]);
                const DVec3 way = rotate(conjugate(normalized(to_double(me.rot))), normalized(foe.pos_m - me.pos_m));
                const Pilot& p = *world.get<Pilot>(id[i]);
                const Vec3 aim = world.get<Helm>(id[i])->aim;
                const DVec3 want = rotate(conjugate(normalized(to_double(me.rot))), to_double(aim));
                s += std::format(" [aim {:4.0f} {:3.0f}; slide {:.1f} {:.1f}; roll {:.1f}]", std::atan2(want.x, -want.z) * 57.3, std::asin(std::clamp(want.y, -1.0, 1.0)) * 57.3, world.get<Helm>(id[i])->right, world.get<Helm>(id[i])->up, world.get<Helm>(id[i])->roll);
                s += std::format(" | {} foe at {:4.0f} deg up {:3.0f}, wants {:4.0f} {:3.0f} {:3.0f}, {:.0f} m/s, spin {:.1f}, doing {}", i ? d.b : d.a, std::atan2(way.x, -way.z) * 57.3, std::asin(way.y) * 57.3, p.lie_deg, p.lie_up_deg, p.lie_roll_deg, length(world.get<RigidBody>(id[i])->velocity_mps), length(world.get<RigidBody>(id[i])->turn_rate_radps) * 57.3, int(p.doing));
            }
            for (int i = 0; i < 2; ++i) {  // what each is firing at: the section, how many guns, what is left of it and of the shield there
                const ShipType& type = world.catalog->ships.at(world.get<Ship>(id[1 - i])->type);
                std::map<i32, int> on;
                for (const u64 p : world.children(id[i])) if (const Turret* u = world.get<Turret>(p); u && u->health_frac > 0 && u->state == TurretState::OnTarget && u->section >= 0) ++on[u->section];
                const Shield& sh = *world.get<Shield>(id[1 - i]);
                size_t holes = 0;
                for (const NetCell& c : world.net) holes += c.ship.id == id[1 - i] && !c.solid;
                s += std::format("\n      {} hull {:.0f}, fore shield {:.0f}%, {} holes, power {:.2f}:", i ? d.a : d.b, world.get<Hull>(id[1 - i])->structure, 100 * sh.fore / sh.most(0), holes, world.get<Hull>(id[1 - i])->power);
                std::map<std::string, float> where;  // what was really hit in the last 5 s
                for (const Event& e : access.events()) if (e.type == "weapon.hit" && e.tick + 300 > world.tick && e.subject.find(i ? "/a" : "/b") != std::string::npos) where[e.data.value("zone", "?") + (e.data.contains("turret") ? "+turret" : "")] += e.data.value("damage", 0.f) + 1;
                for (const auto& [z, n] : where) s += std::format(" hit {} {:.0f},", z, n);
                for (const auto& [z, n] : on)
                    for (const u64 p : world.children(id[1 - i])) if (const Zone* zone = world.get<Zone>(p); zone && world.get<Name>(p)->id == type.zones[size_t(z)].id) s += std::format(" {} x{} ({:.0f}%, hold {:.2f}, armour {:.0f} of {:.0f} mm)", type.zones[size_t(z)].id, n, 100 * zone->structure / zone->structure_max, zone->hold, zone->armour_mm, zone->armour_max_mm);
            }
            std::puts(std::format("{} | {:.0f} m", s, length(world.get<Transform>(id[0])->pos_m - world.get<Transform>(id[1])->pos_m)).c_str());
        }
        if (t % 1800 == 1799) for (int i = 0; i < 2; ++i) curve += std::format("{}{:.0f}", i ? "/" : " ", 100 * world.get<Hull>(id[i])->structure / world.get<Hull>(id[i])->structure_max);
    }
    for (int i = 0; i < 2; ++i) {
        const Hull& h = *world.get<Hull>(id[i]);
        const FireControl& f = *world.get<FireControl>(id[i]);
        float shield = 0, full = 0;
        std::map<i32, int> on;
        int guns = 0;
        if (const Shield* s = world.get<Shield>(id[i])) for (u32 k = 0; k < std::min(6u, s->facings); ++k) { shield += s->*Shield::kEnergy[k]; full += s->most(k); }
        for (const u64 p : world.children(id[i])) if (const Turret* t = world.get<Turret>(p); t && t->health_frac > 0) { ++guns; if (t->section >= 0) ++on[t->section]; }
        int most = 0;
        for (const auto& [s, n] : on) most = std::max(most, n);
        out.line += std::format(" | {} hull {:.0f}% shield {:.0f}% pieces {} shots {} hits {:.0f}% guns {} bearing {:.0f}% ranged {:.2f} sections {} most {} stern {:.0f}%", i ? d.b : d.a, 100 * h.structure / h.structure_max, 100 * shield / std::max(1.f, full), h.pieces, f.shots, 100.0 * f.hits / std::max(1u, f.shots), guns, 100 * ready[i] / std::max(1.0, seen[i]), found[i] / std::max(1.0, seen[i]), on.size(), most, 100 * stern[i] / std::max(1.0, seen[i]));
    }
    out.line += std::format(" | apart {:.0f} m, every 30 s:", gap) + curve;
    return out;
}

}  // namespace

TEST_CASE("duels between great ships" * doctest::skip()) {
    auto scattered = [](Catalog& c) { auto& t = c.rules.turrets; t.battery_size = 1; t.section_worn = t.section_hurt = t.section_join = 0; t.section_share = 0; t.section_keep = 1; for (auto& [id, s] : c.ships) for (auto& u : s.turrets) u.battery = u32(&u - s.turrets.data()); };
    auto loose = [](Catalog& c) { for (auto& [id, s] : c.ships) for (auto& k : s.turret_kinds) k.tighten_to = 1; };
    auto bold = [](Catalog& c) { c.ships.at("isd_imperial_1").caution = 0.f; };
    auto stiff = [](Catalog& c) { c.rules.pilots.angle = 0; };
    auto thin = [](Catalog& c) { for (auto& [id, s] : c.ships) s.shield.layers = 1; };
    struct Way { const char* name; std::function<void(Catalog&)> change; };
    const Way ways[]{{"before", [&](Catalog& c) { scattered(c); loose(c); stiff(c); thin(c); }}, {"no finding range", loose}, {"no batteries", scattered}, {"no angling", stiff}, {"bold isd", bold}, {"all", {}}};
    const char* pick = std::getenv("DUEL");
    const std::pair<const char*, const char*> pairs[]{{"isd_imperial_1", "mc_cruiser"}, {"isd_imperial_1", "isd_imperial_1"}, {"isd_imperial_1", "lunar_cruiser"}, {"mc_cruiser", "lunar_cruiser"}};
    const int seconds = std::getenv("DUEL_S") ? std::atoi(std::getenv("DUEL_S")) : 300;
    struct Job { Duel duel; std::string name; Report got; };
    std::vector<Job> all;
    for (const Way& w : ways) if (!pick || std::string_view(w.name) == pick) for (const auto& [a, b] : pairs) if (!std::getenv("DUEL_PAIR") || std::string(a) + " " + b == std::getenv("DUEL_PAIR")) all.push_back({{a, b, 9000, w.change}, std::format("{}: {} against {}", w.name, a, b), {}});
    std::vector<std::jthread> crew;
    std::atomic<size_t> next{};
    for (int i = 0; i < 6; ++i) crew.emplace_back([&] { Jobs one(1); for (size_t n; (n = next++) < all.size();) all[n].got = fight(one, all[n].duel, std::getenv("DUEL_SEED") ? u64(std::atoi(std::getenv("DUEL_SEED"))) : 11, seconds); });
    crew.clear();
    for (const Job& j : all) MESSAGE(j.name, j.got.end_s < 0 ? ": nobody lost" : std::format(": {} won after {:.0f} s", j.got.winner, j.got.end_s), j.got.line);
}
