// Squadrons: the craft of a hangar fly in groups of up to eight. A squadron keeps the order of its carrier, so whoever takes the place of a
// lost craft carries on with it. Single craft can be told something else. See docs/04-control/fleet/squadrons-and-drones.md.
#include "sim/command.h"

namespace ssg {
namespace {

constexpr u32 kMostInOne = 8;
constexpr u64 kEvery = 10;  // ticks

struct SquadronArgs { EntityRef ship; u32 squadron = 0; std::vector<std::string> craft; std::string order; EntityRef target; };

struct Member { u64 id; Berth* berth; Hangar* hangar; const HangarType* kind; Pilot* pilot; };

const ShipType* type_of(const World& w, u64 id) {
    const Ship* s = w.get<Ship>(id);
    const auto t = s ? w.catalog->ships.find(s->type) : w.catalog->ships.end();
    return t == w.catalog->ships.end() ? nullptr : &t->second;
}
bool stands(const World& w, u64 ship) { const Hull* h = w.get<Hull>(ship); return w.get<Ship>(ship) && !(h && h->destroyed); }
void clear(World& w, u64 ship) { std::erase_if(w.orders, [&](const Order& o) { return o.ship.id == ship; }); }

// Hands the order of its squadron, or one of its own, to one craft.
void tell(World& w, const Member& m, WingTask task, u64 target) {
    clear(w, m.id);
    Pilot& p = *m.pilot;
    if (p.stance == Stance::None || p.stance == Stance::Passive) p.stance = Stance::Hostile;
    m.berth->called = task == WingTask::Home;
    if (task == WingTask::Hunt || task == WingTask::Home) { p.duty = Duty::Hunt; p.post_m = 0; p.post_faces = false; return; }
    if (task == WingTask::Attack) {
        if (p.fire == FireRule::Hold) p.fire = FireRule::Free;
        w.give({0, {m.id}, {target}, OrderKind::Attack});
    } else if (task == WingTask::Protect) w.give({0, {m.id}, {target}, OrderKind::Protect, place_beside(w, m.id, target)});
    else {
        // Squadrons share the circle evenly, each on its own height, and fly in a chain.
        const ShipType* kept = type_of(w, target);
        const ShipType* carrier = type_of(w, m.berth->home.id);
        const auto [mine, all] = [&]() -> std::pair<u32, u32> {
            u32 before = 0, sum = 0;
            if (carrier) for (u32 i = 0; i < carrier->hangars.size(); ++i) { const u32 n = squadrons_in(carrier->hangars[i]); if (i < m.hangar->index) before += n; sum += n; }
            return {before + m.berth->place / squadron_size(*m.kind), std::max(1u, sum)};
        }();
        const double size = kept ? kept->radius_m : 20, r = size * 1.15 + 180;
        const double along = 2 * 3.14159265358979 * r * mine / all + 90.0 * (m.berth->place % squadron_size(*m.kind));
        w.give({0, {m.id}, {target}, OrderKind::Circle, DVec3{along, (double(mine % 3) - 1) * 0.22 * size, 0}, false, {}, float(r)});
    }
}

template <class F> void each_member(World& w, u64 carrier, F f) {
    for (const auto& [id, e] : w.ordered()) {
        Berth* b = w.reg.try_get<Berth>(e);
        if (!b || !b->home.id || !b->hangar.id || (carrier && b->home.id != carrier) || !stands(w, id)) continue;
        Hangar* h = w.find_part<Hangar>(b->hangar.id);
        const ShipType* type = type_of(w, b->home.id);
        Pilot* p = w.reg.try_get<Pilot>(e);
        if (!h || !type || h->index >= type->hangars.size() || !p || p->manned) continue;
        f(Member{id, b, h, &type->hangars[h->index], p});
    }
}

}  // namespace

u32 squadrons_in(const HangarType& h) { return std::max(1u, (h.most_out + kMostInOne - 1) / kMostInOne); }
u32 squadron_size(const HangarType& h) { return std::max(1u, (h.most_out + squadrons_in(h) - 1) / squadrons_in(h)); }

Wing* World::wing(u64 hangar, u32 number) { for (Wing& g : wings) if (g.hangar.id == hangar && g.number == number) return &g; return nullptr; }

void run_squadrons(World& w) {
    if (w.wings.empty() || w.tick % kEvery) return;
    std::erase_if(w.wings, [&](Wing& g) {
        const Hangar* h = w.get<Hangar>(g.hangar.id);
        const u64 carrier = h ? w.get<Parent>(g.hangar.id)->owner.id : 0;
        if (!h || !stands(w, carrier)) return true;
        if ((g.task == WingTask::Attack || g.task == WingTask::Protect || g.task == WingTask::Circle) && !stands(w, g.target.id)) {
            // Done, or nobody left to keep: back to the carrier.
            w.emit("squadron.done", carrier, {{"squadron", g.number}, {"order", g.task == WingTask::Attack ? "attack" : "protect"}});
            g.task = WingTask::Protect;
            g.target = {carrier};
        }
        return false;
    });
    each_member(w, 0, [&](const Member& m) {
        const Wing* g = w.wing(m.berth->hangar.id, m.berth->place / squadron_size(*m.kind));
        if (!g || m.berth->own || m.berth->phase != BerthPhase::Out) return;
        if (g->task == WingTask::Home ? !m.berth->called : g->task != WingTask::Hunt && !m.berth->called && !w.order_of(m.id)) tell(w, m, g->task, g->target.id);
    });
}

void register_squadron_commands(CommandRegistry& r) {
    auto c = r.add<SquadronArgs>("squadron.order", CommandKind::Intent, "Tells the squadrons of a carrier, or single craft of it, what to do. Who is still in the hangar is sent out. A squadron keeps its order, also for craft that take the place of lost ones.");
    c.arg("ship", &SquadronArgs::ship).need().has("Ship").doc("The carrier");
    c.arg("squadron", &SquadronArgs::squadron).doc("Its number, from 1, as in /squadrons. 0 and no craft: all of them");
    c.arg("craft", &SquadronArgs::craft).doc("Or single craft, by path; they go back to their squadron's order when theirs is done");
    c.arg("order", &SquadronArgs::order).need().one_of({"hunt", "attack", "protect", "circle", "home", "launch"}).doc("hunt: any enemy. protect: stay beside and fight who comes near. circle: fly round it and stay there. home: land and stay. launch: send out all that are missing");
    c.arg("target", &SquadronArgs::target).doc("Whom to attack, or to protect or circle. Left out: the target of the carrier, or the carrier itself");
    c.example({{"ship", "/ships/red_1"}, {"squadron", 1}, {"order", "circle"}}).raises({"hangar.launched", "squadron.done"}).see({"/squadrons"});
    c.apply([](Context& x, const SquadronArgs& a) -> Result {
        World& w = x.world;
        const u64 ship = a.ship.id;
        const ShipType* type = type_of(w, ship);
        std::vector<std::pair<u64, Hangar*>> bays;
        for (const u64 p : w.children(ship)) if (Hangar* h = w.find_part<Hangar>(p); h && type && h->index < type->hangars.size()) bays.emplace_back(p, h);
        std::ranges::sort(bays, {}, [](const auto& b) { return b.second->index; });
        if (x.dry_run && bays.empty()) return ok();
        if (bays.empty()) return fail("precondition_failed", "This ship has no hangar.", "ship");
        const WingTask task = a.order == "attack" ? WingTask::Attack : a.order == "protect" ? WingTask::Protect : a.order == "circle" ? WingTask::Circle : a.order == "home" ? WingTask::Home : WingTask::Hunt;
        const bool launch = a.order == "launch";
        u64 target = a.target.id;
        if (!target && task == WingTask::Attack) { const FireControl* f = w.get<FireControl>(ship); target = f ? f->target.id : 0; }
        else if (!target) target = ship;
        if (task == WingTask::Attack && (!target || !stands(w, target))) return fail("precondition_failed", "There is no target: lock one, or name one.", "target");
        if (target && !w.get<Ship>(target)) return fail("unknown_target", "The target is not a ship.", "target");
        if (task == WingTask::Attack && w.get<Ship>(target)->side == w.get<Ship>(ship)->side) return fail("bad_argument", "The target is on the same side.", "target");

        std::set<u64> single;
        for (const std::string& p : a.craft) {
            const u64 id = w.id_of(p);
            const Berth* b = id ? w.get<Berth>(id) : nullptr;
            if (!b || b->home.id != ship) return fail("unknown_target", std::format("{} is not a craft of this carrier.", p), "craft");
            single.insert(id);
        }
        u32 all = 0;
        for (const auto& [id, h] : bays) all += squadrons_in(type->hangars[h->index]);
        if (a.squadron > all) return fail("unknown_target", std::format("This ship has squadrons 1 to {}.", all), "squadron");
        if (x.dry_run) return ok();

        u32 told = 0, leaving = 0, number = 0;
        for (const auto& [bay, h] : bays) {
            const HangarType& kind = type->hangars[h->index];
            const u32 size = squadron_size(kind);
            std::vector<Member> members;
            each_member(w, ship, [&](const Member& m) { if (m.berth->hangar.id == bay) members.push_back(m); });
            if (h->recall && (single.empty() || std::ranges::any_of(members, [&](const Member& m) { return single.contains(m.id); }))) {  // all were called home: now only those that are not told otherwise
                h->recall = false;
                for (const Member& m : members) m.berth->called = true;
            }
            for (const Member& m : members) if (single.contains(m.id) && !launch) { m.berth->own = true; tell(w, m, task, target); ++told; }
            for (u32 k = 0; k < squadrons_in(kind); ++k) {
                ++number;
                if (a.squadron ? number != a.squadron : !single.empty()) continue;
                const u32 full = std::min(size, kind.most_out - std::min(kind.most_out, k * size));
                Wing* g = w.wing(bay, k);
                if (!g && !launch) g = &w.wings.emplace_back(Wing{{bay}, k, WingTask::Hunt, {}});
                if (g && !launch) { g->task = task; g->target = {task == WingTask::Hunt || task == WingTask::Home ? 0 : target}; }
                else if (g && g->task == WingTask::Home) g->task = WingTask::Hunt;
                u32 flying = 0;
                for (const Member& m : members) {
                    if (m.berth->place / size != k) continue;
                    ++flying;
                    if (launch) { if (m.berth->called && !m.berth->own) m.berth->called = false; continue; }
                    m.berth->own = false;
                    tell(w, m, task, target);
                    ++told;
                }
                if (task == WingTask::Home) { h->squads &= ~(1u << k); continue; }
                if (h->lost || (!launch && flying)) continue;
                const u32 more = std::min(full - std::min(full, flying), h->stored);
                if (more) { h->squads |= 1u << k; h->wanted = std::min(h->stored, h->wanted + more); leaving += more; }
            }
            if (!h->squads && task == WingTask::Home && single.empty()) h->wanted = 0;
        }
        return ok({{"told", told}, {"will_leave", leaving}});
    });
}

}  // namespace ssg
