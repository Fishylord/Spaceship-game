// Who sees whom. Every side has one picture that all its ships share. See docs/02-simulation/ship-systems/sensors.md.
#include "sim/world.h"

namespace ssg {
namespace {
constexpr u64 kLookTicks = 10;
constexpr size_t kMostLines = 4;  // of the observers in reach, so many look for a free line of sight
constexpr float kGreatM = 60, kHurtS = 5;
}  // namespace

const Contact* World::contact(std::string_view side, u64 ship) const {
    const auto it = std::ranges::lower_bound(contacts, std::pair(side, ship), {}, [](const Contact& c) { return std::pair(std::string_view(c.side), c.ship.id); });
    return it != contacts.end() && it->side == side && it->ship.id == ship ? &*it : nullptr;
}

void run_sight(World& w) {
    if (w.tick % kLookTicks) return;
    const auto& rules = w.catalog->rules.sight;
    struct One { u64 id; entt::entity e; const ShipType* type; DVec3 at, v; DQuat rot; HullState now; std::string_view side; float glow; bool looks, dead; u64 hit_by; };
    std::vector<One> all;
    std::set<std::string_view> sides;
    for (const Rig& r : w.rigs()) {
        const Ship* s = w.reg.try_get<Ship>(r.e);
        const auto type = s ? w.catalog->ships.find(s->type) : w.catalog->ships.end();
        if (type == w.catalog->ships.end() || w.in_hangar(r.e)) continue;
        const Hull* hull = w.reg.try_get<Hull>(r.e);
        const Pilot* p = w.reg.try_get<Pilot>(r.e);
        if (hull && hull->from.id) continue;  // pieces are there for everyone to see
        float push = 0, most = 0;
        for (const auto e : r.engines) if (const Engine& one = w.reg.get<Engine>(e); !one.thruster) { push += std::abs(one.output_frac) * one.force_max_n; most += one.force_max_n; }
        const bool dead = hull && hull->destroyed;
        const Transform& t = w.reg.get<Transform>(r.e);
        all.push_back({r.id, r.e, &type->second, t.pos_m, w.reg.get<RigidBody>(r.e).velocity_mps, normalized(to_double(t.rot)), type->second.radius_m > kGreatM ? w.hull_state(r.e, type->second) : HullState{}, s->side, most > 0 ? push / most : 0, !dead, dead, p && p->hurt_s < kHurtS ? p->hit_by.id : 0});
        if (!dead) sides.insert(s->side);
    }
    std::vector<Contact> next;
    if (sides.size() < 2) { w.contacts.clear(); return; }
    std::vector<std::pair<double, const One*>> near;
    for (const std::string_view side : sides) for (const One& o : all) {
        if (o.side == side) continue;
        const Contact* before = w.contact(side, o.id);
        // How well it is seen: 1 at the edge of sight, more when closer. The best few observers look whether a great hull is in the way.
        near.clear();
        bool hit = false;
        for (const One& me : all) {
            if (me.side != side || !me.looks) continue;
            hit |= me.hit_by == o.id;  // whoever shoots gives itself away
            const double far = std::max(1.0, length(o.at - me.at) - me.type->radius_m - o.type->radius_m);
            near.emplace_back(rules.reach(me.type->radius_m, o.type->radius_m, o.glow) / far, &me);
        }
        std::ranges::sort(near, [](const auto& a, const auto& b) { return a.first != b.first ? a.first > b.first : a.second->id < b.second->id; });
        const double best = near.empty() ? 0 : near[0].first;
        double clear = 0;
        for (size_t i = 0; i < std::min(kMostLines, near.size()) && near[i].first >= 1 && clear == 0; ++i) {
            const One& me = *near[i].second;
            const DVec3 way = o.at - me.at;
            const double far = length(way);
            const bool blocked = std::ranges::any_of(all, [&](const One& x) {
                if (x.type->radius_m <= kGreatM || x.id == me.id || x.id == o.id || x.type->radius_m < o.type->radius_m) return false;
                const double along = std::clamp(dot(x.at - me.at, way) / std::max(1.0, far * far), 0.0, 1.0);
                if (length(me.at + way * along - x.at) > x.type->radius_m) return false;
                const DQuat to = conjugate(x.rot);
                return x.type->first(rotate(to, me.at - x.at), rotate(to, o.at - x.at), x.now).has_value();
            });
            if (!blocked) clear = near[i].first;
        }
        Contact c = before ? *before : Contact{};
        c.side = side;
        c.ship = {o.id};
        c.now = clear * rules.know_share >= 1 || (clear >= 1 && c.best == Sight::Known) ? Sight::Known : clear >= 1 || hit ? Sight::Track : best * rules.signal_factor >= 1 ? Sight::Signal : Sight::None;
        if (o.dead && c.now == Sight::Signal) c.now = Sight::None;
        if (c.now >= Sight::Track) { c.best = std::max(c.best, c.now); c.at = o.at; c.velocity_mps = o.v; c.error_m = c.age_s = 0; }
        else {
            c.age_s += float(kLookTicks * kTickSeconds);
            c.at = c.at + c.velocity_mps * (kLookTicks * kTickSeconds);
            const u64 every = std::max<u64>(kLookTicks, u64(rules.signal_s / kTickSeconds) / kLookTicks * kLookTicks);
            if (c.best >= Sight::Track && c.age_s > rules.remember_s) { c.best = Sight::Signal; c.velocity_mps = {}; }
            if (c.best >= Sight::Track) c.error_m += float((10 + 0.25 * length(o.v)) * kLookTicks * kTickSeconds);
            else if (c.now == Sight::Signal && (!before || before->now != Sight::Signal || c.error_m <= 0 || w.tick % every == 0)) {  // only roughly where, and not every moment
                const double far = near[0].second ? length(o.at - near[0].second->at) : 0;
                auto die = [&](u32 n) { return random_unit(w.seed, o.id ^ hash_bytes(side.data(), side.size()), Stream::AiChoice, w.tick, 20 + n) * 2 - 1; };
                c.error_m = float(rules.signal_error * far);
                c.at = o.at + DVec3{die(0), die(1) * 0.5, die(2)} * (0.7 * c.error_m);
                c.velocity_mps = {};
                c.best = Sight::Signal;
            } else if (c.now == Sight::None && c.best < Sight::Track) continue;
        }
        if (o.dead && c.now < Sight::Track) continue;
        next.push_back(std::move(c));
    }
    w.contacts = std::move(next);  // already by side and ship: sides are sorted, and so are the rigs
}

}  // namespace ssg
