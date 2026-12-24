// Ships that fly themselves. A pilot uses the same stick and trigger as a player: it only writes Helm and FireControl.
// See docs/04-control/ai/battle-pilots.md.
#include "sim/world.h"

namespace ssg {
namespace {

constexpr double kDt = kTickSeconds, kPi = 3.14159265358979323846, kRad = kPi / 180;
constexpr u64 kThinkTicks = 15;

struct Seen {  // what everyone can see of a ship this tick
    u64 id{};
    entt::entity e{};
    const Rig* rig{};
    DVec3 at, v;
    DQuat rot;
    const ShipType* type{};
    std::string_view side;
    bool great{};          // too large to dodge
    bool dead{}, hunts{};  // hunts: shoots at others without being asked
    u32 hunters{};         // pilots that are after it
    Vec3 low, high;        // the box round what is left of it
    float reach{};         // of that box, from its middle
    u64 from{};            // a piece: of which ship
};

DVec3 local_of(const Seen& o, DVec3 p) { return rotate(conjugate(o.rot), p - o.at); }
DVec3 forward(const Seen& o) { return rotate(o.rot, DVec3{0, 0, -1}); }

// The way out of a box from a point beside or in it, in the box's own frame.
DVec3 out_of(DVec3 p, Vec3 low, Vec3 high) {
    const DVec3 held{std::clamp(p.x, double(low.x), double(high.x)), std::clamp(p.y, double(low.y), double(high.y)), std::clamp(p.z, double(low.z), double(high.z))}, d = p - held;
    if (length(d) > 1e-6) return normalized(d);
    const DVec3 mid = to_double((low + high) * 0.5f), half = to_double((high - low) * 0.5f), in{(p.x - mid.x) / half.x, (p.y - mid.y) / half.y, (p.z - mid.z) / half.z};
    return length(in) > 1e-6 ? normalized(in) : DVec3{0, 1, 0};
}

// Where to point so that a shot meets something that moves on as it does now.
DVec3 lead(DVec3 to, DVec3 velocity, double speed) {
    DVec3 at = to;
    for (int i = 0; i < 4; ++i) at = to + velocity * std::min(8.0, length(at) / std::max(1.0, speed));
    return at;
}

struct Cockpit {
    World& w;
    const std::vector<Seen>& all;
    const Seen& me;
    Pilot& p;
    Helm& h;
    FireControl* fc;
    const Handling& feel;
    const WeaponRules& rules;
    const WeaponType* gun{};  // one that points ahead; null: turrets, or nothing
    bool big;
    const std::vector<u8>* seen{};  // whom my side sees, by place in `all`
    Order* task{};                  // what I am told to do
    bool more{};                    // and something after it

    bool sees(const Seen& o) const { return !seen || (*seen)[size_t(&o - all.data())]; }
    double dice(u32 n) const { return random_unit(w.seed, me.id, Stream::AiChoice, w.tick, n); }
    const Seen* find(u64 id) const {
        const auto it = std::ranges::lower_bound(all, id, {}, &Seen::id);
        return it != all.end() && it->id == id ? &*it : nullptr;
    }
    bool angry(const Seen& o) const { return p.angry_s > 0 && o.side == p.angry_at; }

    // Bends a course round everything that is in the way within the next few seconds.
    DVec3 clear_way(DVec3 way) const {
        const double speed = std::max(length(me.v), 0.3 * feel.speed_limit_mps), look = big ? 45 : 3.5, room = big ? me.type->radius_m * 0.25 : 25;
        DVec3 push;
        for (const Seen& o : all) {
            if (o.id == me.id || (big && (o.from == me.id || o.reach < me.type->radius_m / 8))) continue;  // a great ship pushes small things aside
            const DVec3 v = me.v - o.v;
            const double reach = o.type->radius_m + me.type->radius_m + room;
            if (length(o.at - me.at) > reach + (speed + length(o.v)) * look) continue;
            for (const double share : {0.15, 0.4, 1.0}) {
                const double t = look * share;
                const DVec3 there = local_of(o, me.at + (v * 0.5 + way * (speed * 0.5)) * t);
                const double gap = distance_to_box(to_float(there), o.low, o.high) - me.type->radius_m * (big ? 0.6 : 1.0) - room;
                if (gap >= room * 2) continue;
                push = push + rotate(o.rot, out_of(there, o.low, o.high)) * ((1 - gap / (room * 2)) * (1.2 - share) * 1.6);
                break;
            }
        }
        const double n = length(push);
        return n > 1e-9 ? normalized(way + push * (std::min(n, 4.0) / n)) : way;
    }
    // The same for a great ship in a fight, which goes one way and points another: only what it is really about to run into counts.
    DVec3 keep_clear(DVec3 nose) const {
        DVec3 push;
        const double room = me.type->radius_m * 0.15;
        for (const Seen& o : all) {
            if (o.id == me.id || o.from == me.id || o.reach < me.type->radius_m / 8) continue;
            const DVec3 v = me.v - o.v;
            if (length(o.at - me.at) > o.type->radius_m + me.type->radius_m + room * 2 + length(v) * 40) continue;
            for (const double t : {0.0, 12.0, 25.0, 40.0}) {
                const DVec3 there = local_of(o, me.at + v * t);
                const double gap = distance_to_box(to_float(there), o.low, o.high) - me.type->radius_m * 0.7;
                if (gap >= room) continue;
                push = push + rotate(o.rot, out_of(there, o.low, o.high)) * ((1 - gap / room) * (1.2 - t / 50));
                break;
            }
        }
        const double n = length(push);
        return n > 1e-9 ? normalized(nose + push * (std::min(n, 2.0) / n)) : nose;
    }
    void steer(DVec3 way, double throttle, DVec3 up = {0, 1, 0}, bool lying = false) {
        h.engaged = h.aiming = h.assist_rotation = h.assist_translation = h.assist_limiter = true;
        h.aim = to_float(lying ? keep_clear(way) : clear_way(normalized(way)));
        h.pitch = h.yaw = h.forward = 0;
        h.throttle = float(std::clamp(throttle, -1.0, 1.0));
        // Great ships stay upright, or as their captain wants them.
        h.roll = big ? std::clamp(float(dot(rotate(me.rot, DVec3{1, 0, 0}), up)) * 1.5f, -0.6f, 0.6f) : 0;
    }
    void weave(double strength) {  // makes a hard target; each ship at its own pace
        const double t = double(w.tick) * kDt + double(me.id % 97);
        h.right = float(strength * std::sin(t * 2.3));
        h.up = float(strength * std::sin(t * 1.7 + 1));
    }
    bool friend_ahead(DVec3 way, double reach) const {
        for (const Seen& o : all) {
            if (o.id == me.id || o.side != me.side || o.dead) continue;
            const DVec3 d = o.at - me.at;
            const double along = dot(d, way), wide = o.type->radius_m + 6 + along * 0.01;
            if (along > 0 && along - o.type->radius_m < reach && dot(d, d) - along * along < wide * wide) return true;
        }
        return false;
    }

    // ---- whom to fight
    // What the orders leave open: see docs/04-control/fleet/orders.md.
    bool may_fight(const Seen& o) const {
        if (task && task->kind == OrderKind::Attack) return o.id == task->target.id;
        if (p.stance == Stance::Passive) return true;
        if (p.fire == FireRule::Hold || (p.fire == FireRule::Answer && !angry(o))) return false;
        const auto within = [&](DVec3 middle, double reach) { return length(o.at - middle) - o.type->radius_m < reach; };
        const double guns = std::max(double(me.type->gun_range_m), gun ? double(gun->range_m) : 0.0), near = std::max(double(rules.pilots.guard_m), big ? guns : 0.0);
        if (task && task->kind == OrderKind::Move) return within(me.at, guns);
        if (task) { const Seen* kept = find(task->target.id); return kept && within(kept->at, (big ? near : 0.6 * near) + kept->type->radius_m); }
        if (p.duty == Duty::Hold) return within(me.at, guns);
        if (p.duty == Duty::Guard) return within(p.home, p.post_m > 0 ? double(p.post_m) : near);
        return true;
    }
    const Seen* choose() {
        if (task && task->kind == OrderKind::Attack) { const Seen* o = find(task->target.id); return o && !o->dead && sees(*o) ? o : nullptr; }
        const Seen* best = nullptr;
        // Two of three fighters that still carry something against great ships go for those; the third keeps other fighters off them.
        const WeaponType* carried = nullptr;
        if (!big && me.id % 3) for (const auto e : me.rig->launchers) if (const Launcher& l = w.reg.get<Launcher>(e); l.loaded && l.health_frac > 0) { carried = w.catalog->weapon(l.weapon); break; }
        double least = p.stance == Stance::Passive ? std::max<double>(rules.pilots.flee_m, 0) : rules.pilots.sight_m;
        for (const Seen& o : all) {
            if (o.id == me.id || o.dead || o.side == me.side) continue;
            if (!sees(o) || !may_fight(o)) continue;
            if (p.stance == Stance::Neutral && !angry(o)) continue;
            if (p.stance == Stance::Passive && !angry(o) && !o.hunts) continue;
            const double far = std::max(0.0, length(o.at - me.at) - o.type->radius_m);
            if (far > rules.pilots.sight_m || (p.stance == Stance::Passive && !angry(o) && far > rules.pilots.flee_m)) continue;
            double score = far + 400;
            if (p.stance != Stance::Passive) {
                const double a = me.type->radius_m, b = o.type->radius_m;
                score *= 1 + 0.35 * std::abs(std::log2(std::max(a, b) / std::min(a, b)));  // each prefers its own size
                if (a > 60 && b < a / 8) score *= 6;                                       // a great ship leaves small ones to its turrets
                score *= 1 + 0.4 * double(o.hunters - (o.id == p.foe.id && o.hunters ? 1 : 0)) / (o.type->radius_m > 60 ? 6 : 1);  // and one that is not taken
                if (carried && b > 60) if (const double likes = rules.liking(carried->role, o.type->ship_class); likes > 1) score *= 0.3 / likes;
                if (o.id == p.foe.id) score *= 0.7;
            }
            if (o.id == p.hit_by.id && p.hurt_s < 8) score *= 0.6;
            if (p.stance == Stance::Passive ? far < least || !best : !best || score < least) { best = &o; least = p.stance == Stance::Passive ? far : score; }
        }
        return best;
    }
    void lock(const Seen* o) {
        if (!fc) return;
        if (!o) { if (fc->locked) { fc->locked = false; fc->target = {}; } return; }
        if (fc->target.id != o->id) { fc->target = {o->id}; fc->track_s = 0; fc->seen_accel = {}; fc->seen_velocity = o->v; }
        fc->locked = true;
    }

    // ---- what to do
    void wait() {
        p.doing = Doing::Waiting;
        const double range = p.post_m > 0 && p.duty != Duty::Hunt ? 0.7 * p.post_m : 1500 + 6.0 * me.type->radius_m;
        if (p.timer_s <= 0 || dot(to_double(p.way), to_double(p.way)) < 0.5) {  // another way every now and then, but never far from home
            p.timer_s = float(big ? 60 : 15);
            const double turn = 2 * kPi * dice(0);
            const DVec3 spot = p.home + DVec3{std::cos(turn), (dice(1) - 0.5) * 0.4, std::sin(turn)} * range;
            p.way = to_float(normalized(spot - me.at));
        }
        h.right = h.up = 0;
        steer(to_double(p.way), 0.25);
    }

    // ---- going to a place and staying there
    void roll_to(DVec3 up) {
        const double off = std::atan2(dot(rotate(me.rot, DVec3{1, 0, 0}), up), dot(rotate(me.rot, DVec3{0, 1, 0}), up));
        h.roll = std::abs(off) < 0.01 ? 0 : float(std::clamp(off * 1.2, -0.8, 0.8));
    }
    // Flies to a place that may itself move, slows down in time, and lies there as asked. Returns how far it still is.
    // Far away the nose leads; for the last bit, and for short ways, it slides, since side thrusters can carry it there.
    double go_to(DVec3 place, DVec3 carried, const DQuat* face, double pace, bool pass) {
        const double top = feel.speed_limit_mps, limit = pace > 0 ? std::min(pace, top) : top;
        const DVec3 to = place - me.at;
        const double far = length(to), brake = std::max(0.2, 0.6 * std::min(double(feel.rev_mps2), 1.5 * double(feel.side_mps2)));
        const double rate = pass ? limit : std::min({limit, std::sqrt(2 * brake * far), far * std::min(0.5, 0.45 * double(feel.velocity_gain))});
        const DVec3 dir = far > 1e-3 ? to * (1 / far) : DVec3{};
        const bool slides = !pass && rate <= 0.24 * top;
        h.engaged = h.aiming = h.assist_rotation = h.assist_translation = h.assist_limiter = true;
        h.pitch = h.yaw = h.forward = 0;
        DVec3 want = carried + dir * rate;
        if (slides) {  // beside others: gives way to whoever is about to be touched
            for (const Seen& o : all) {
                if (o.id == me.id || o.reach < me.type->radius_m / 8 || length(o.at - me.at) > o.type->radius_m + me.type->radius_m * 1.5 + 30) continue;
                const DVec3 local = local_of(o, me.at);
                const double gap = distance_to_box(to_float(local), o.low, o.high) - me.type->radius_m, room = 0.15 * me.type->radius_m + 5;
                if (gap < room) want = want + rotate(o.rot, out_of(local, o.low, o.high)) * (0.2 * top * std::min(1.0, 1 - gap / room));
            }
        } else if (length(want) > 1) want = clear_way(normalized(want)) * length(want);
        const DVec3 own = rotate(conjugate(me.rot), want);
        const double side = 0.25 * top;
        const DVec3 flat = [&] { DVec3 f = forward(me); if (std::abs(f.y) < 0.9) f.y = 0; return normalized(f); }();
        const bool turned = slides || length(want) < 1;
        const DVec3 aim = !turned ? normalized(want) : face ? rotate(*face, DVec3{0, 0, -1}) : length(carried) > 0.2 * top ? normalized(carried) : flat;
        const double along = -own.z / top;
        h.aim = to_float(aim);
        h.throttle = float(std::clamp(turned ? along : std::max(0.0, along), -1.0, 1.0));
        h.right = turned || big ? float(std::clamp(own.x / side, -1.0, 1.0)) : 0;
        h.up = turned || big ? float(std::clamp(own.y / side, -1.0, 1.0)) : 0;
        h.roll = 0;
        if (turned && face) roll_to(rotate(*face, DVec3{0, 1, 0}));
        else if (big || turned) roll_to({0, 1, 0});
        return far;
    }
    bool lies_as(const DQuat& face) const {
        return dot(forward(me), rotate(face, DVec3{0, 0, -1})) > 0.9986 && dot(rotate(me.rot, DVec3{0, 1, 0}), rotate(face, DVec3{0, 1, 0})) > 0.9945;  // 3 and 6 degrees
    }
    void shoot_past(const Seen* foe) {  // fixed guns fire if somebody happens to be in front of them
        if (foe && gun && fc && p.stance != Stance::Passive) shoot(*foe, lead(foe->at - me.at, foe->v - me.v, gun->speed_mps));
    }
    void travel(const Seen* foe) {
        p.doing = Doing::Moving;
        const DQuat face = to_double(task->face);
        const bool pass = more && !task->faces;
        const double far = go_to(task->at, {}, task->faces ? &face : nullptr, task->pace_mps, pass), near = std::max(6.0, 2.0 * me.type->radius_m * rules.pilots.arrive_share);
        if (pass ? far < std::max(80.0, 1.2 * me.type->radius_m) + 0.5 * length(me.v) : far < near && length(me.v) < 0.03 * feel.speed_limit_mps + 1 && (!task->faces || lies_as(face))) task->done = true;
        shoot_past(foe);
    }
    void stay_beside(const Seen& kept, const Seen* foe) {
        p.doing = Doing::Holding;
        go_to(kept.at + rotate(kept.rot, task->at), kept.v, &kept.rot, 0, false);
        shoot_past(foe);
    }
    // Round another ship, in a chain with the others: each flies after a point that runs along the circle.
    void circle(const Seen& kept, const Seen* foe) {
        p.doing = Doing::Holding;
        const double r = std::max(50.0, double(task->radius_m)), pace = std::min(0.45 * double(feel.speed_limit_mps), std::sqrt(0.6 * double(feel.side_mps2) * r));
        const double at = task->at.x / r + std::fmod(pace / r * double(w.tick) * kTickSeconds, 2 * kPi);
        const DVec3 out{std::cos(at), 0, std::sin(at)}, on{-out.z, 0, out.x};
        go_to(kept.at + out * r + DVec3{0, task->at.y, 0}, kept.v + on * pace, nullptr, 0, false);
        shoot_past(foe);
    }
    void stay_at_post(const Seen* foe) {
        p.doing = Doing::Holding;
        DQuat face = to_double(p.post_rot);
        const bool aims = foe && gun && fc;  // guns that only point ahead: turns to whoever comes into reach, but does not go after him
        const DVec3 want = aims ? lead(foe->at - me.at, foe->v - me.v, gun->speed_mps) : DVec3{};
        const double far = go_to(p.home, {}, p.post_faces ? &face : nullptr, 0, false);
        if (aims && far < 200) { h.aim = to_float(normalized(want)); h.roll = 0; }
        if (aims) shoot(*foe, want);
    }
    // Nobody in sight, but something is known: goes and looks.
    bool search() {
        const Contact* best = nullptr;
        double least = 1e300;
        for (const Contact& c : w.contacts) {
            if (c.side != me.side || c.now >= Sight::Track || (task && task->kind == OrderKind::Attack && c.ship.id != task->target.id)) continue;
            const double far = length(c.at - me.at);
            if (c.now == Sight::None && far < 0.3 * w.catalog->rules.sight.base_m) continue;  // been there
            if (const Seen* o = find(c.ship.id); !o || o->dead) continue;
            const double score = far * (c.ship.id % 5 == me.id % 5 ? 0.8 : 1);  // not all to the same one
            if (score < least) { least = score; best = &c; }
        }
        if (!best) return false;
        p.doing = Doing::Searching;
        h.right = h.up = 0;
        steer(best->at + best->velocity_mps * 5.0 - me.at, big ? 0.8 : 0.7);
        return true;
    }

    // The spot to shoot at: the ship, or on a great one a block of its hull. Each run goes for another one, and rather for one whose shield
    // is torn or whose hull is hurt; how much rather, spot_dice in data/weapons.json says.
    DVec3 spot_on(const Seen& o) {
        if (o.type->radius_m < 60) { p.spot_zone = -1; return o.at; }
        const Hull* hull = w.reg.try_get<Hull>(o.e);
        const bool lost = p.spot_zone >= 0 && hull && hull->lost().has(u32(p.spot_zone));
        if (p.spot_run != p.run || ((lost || p.spot_zone < 0) && (w.tick + me.id) % 60 == 0)) {  // nothing to aim at: look again every second, it costs much
            p.spot_run = p.run;
            const auto s = pick_section(w, *o.rig, *o.type, w.hull_state(o.e, *o.type), local_of(o, me.at), me.id, p.run, rules.pilots.spot_dice);
            p.spot_zone = s ? i32(s->zone) : -1;
            if (s) p.spot = s->spot;
        }
        return p.spot_zone < 0 ? o.at : o.at + rotate(o.rot, to_double(p.spot));
    }
    // Which side of a great ship is worn, as a direction in system axes; its length says how much, 0 to 1.
    DVec3 worn_side(const Seen& o) const {
        const Wear wear = wear_of(o);
        DVec3 sum;
        double size = 0;
        for (const Piece& z : wear.hull) { sum = sum + z.out * (z.size * z.hurt); size += z.size; }
        sum = sum * (1.5 / std::max(1e-9, size));
        for (i32 k = 0; k < 6; ++k) sum = sum + to_double(net_frame(k).out) * (0.6 * wear.bare[k]);
        const double n = length(sum);
        return rotate(o.rot, n > 1 ? sum * (1 / n) : sum);
    }

    // ---- missiles and torpedoes
    // Sends some off when it pays: at whom they are made for, at a distance from which they can still turn, and at a great ship rather where
    // its shield is torn, since there are few of them. See docs/04-control/ai/battle-pilots.md.
    // Whether a tube points at it well enough. Only great ships have tubes that point different ways.
    bool faces(const Launcher& tube, const Seen& foe) const {
        const WeaponType* t = w.catalog->weapon(tube.weapon);
        if (!me.great || !t || !t->flight) return true;
        const DVec3 d = foe.at - me.at;
        const double far = std::max(1.0, length(d)), edge = std::atan2(foe.reach * 0.4, far);
        return std::acos(std::clamp(dot(d, rotate(me.rot, to_double(tube.axis))) / far, -1.0, 1.0)) - edge < t->flight->lock_deg * kRad;
    }
    void use_missiles(const Seen& foe) {
        if (!fc || me.rig->launchers.empty() || fc->launch || p.missile_wait_s > 0) return;
        const WeaponType* t = nullptr;
        u32 loaded = 0, tubes = 0;
        for (const auto e : me.rig->launchers) if (const Launcher& l = w.reg.get<Launcher>(e); l.health_frac > 0 && faces(l, foe)) { ++tubes; loaded += l.loaded; if (l.loaded) t = w.catalog->weapon(l.weapon); }
        if (!t || !t->flight || fc->target.id != foe.id || fc->seeker_s < t->flight->lock_s) return;
        const double far = length(foe.at - me.at) - foe.reach, likes = rules.liking(t->role, foe.type->ship_class);
        const bool great = foe.type->radius_m > 60;
        if (likes < 1) {  // not made for this one: only if there is nothing better about, and from close by
            if (std::ranges::any_of(all, [&](const Seen& o) { return !o.dead && o.side != me.side && o.hunts && rules.liking(t->role, o.type->ship_class) >= 1; })) return;
        }
        const double cruise = std::max(1.0f, t->speed_mps), run_up = cruise * cruise / (2 * std::max(0.1f, t->flight->thrust_mps2));
        if (far > (great ? 0.85 : 0.6) * t->range_m * (likes < 1 ? 0.6 : 1) || far < (great ? 0.25 : 0.5) * run_up) return;
        if (friend_ahead(normalized(foe.at - me.at), far)) return;
        if (!great) {  // one at a time, and not at somebody who crosses fast
            const DVec3 v = foe.v - me.v, way = normalized(foe.at - me.at);
            if (length(v - way * dot(v, way)) > 0.4 * cruise) return;
            fc->launch = 1;
            p.missile_wait_s = float(4 + far / cruise);
            return;
        }
        if (me.great) { if (loaded * 3 < tubes * 2) return; fc->launch = loaded; p.missile_wait_s = 20; return; }  // a great ship sends a whole salvo
        const Vec3 spot = p.spot_zone >= 0 ? p.spot : Vec3{};
        const float worn = p.spot_zone >= 0 ? shield_wear(w, foe.id, foe.e, *foe.type, spot, normalized(spot)) : 0;
        const double chance = worn > rules.pilots.torpedo_worn || !w.reg.try_get<Shield>(foe.e) ? 1 : rules.pilots.torpedo_anyway;
        if (random_unit(w.seed, me.id, Stream::AiChoice, p.run, 9) < chance) fc->launch = std::min(2u, loaded);
        p.missile_wait_s = 6;
    }
    // Turns hard across the path of a missile that is about to hit: it is faster, so it turns wider, and flies past.
    bool dodge() {
        if (big || w.missiles.empty()) return false;
        const Missile* worst = nullptr;
        double soonest = rules.missiles.dodge_s;
        for (const Missile& m : w.missiles) {
            if (m.target.id != me.id || m.hp <= 0) continue;
            const DVec3 d = me.at - m.pos_m;
            const double closing = dot(m.velocity_mps - me.v, normalized(d)), time = length(d) / std::max(1.0, closing);
            if (closing > 0 && time < soonest) { soonest = time; worst = &m; }
        }
        if (!worst) return false;
        const DVec3 line = normalized(worst->velocity_mps - me.v), up = rotate(me.rot, DVec3{0, 1, 0});
        DVec3 across = up - line * dot(up, line);
        if (length(across) < 0.2) { const DVec3 side = rotate(me.rot, DVec3{1, 0, 0}); across = side - line * dot(side, line); }
        p.doing = Doing::Dodging;
        if (fc) fc->firing = false;
        weave(1);
        steer(normalized(across) + forward(me) * 0.25, 1);
        return true;
    }

    // ---- going home: to be repaired, fuelled and armed
    struct Home { const Seen* carrier; Mouth mouth; const HangarType* kind; };
    std::optional<Home> nearest_home() const {
        std::optional<Home> best;
        double least = rules.pilots.home_m;
        for (const Seen& o : all) {
            if (o.dead || o.side != me.side || o.rig->hangars.empty()) continue;
            const Berth* b = w.reg.try_get<Berth>(me.e);
            const Hangar* own = b && b->home.id == o.id ? w.get<Hangar>(b->hangar.id) : nullptr;
            for (const auto e : o.rig->hangars) {
                const Hangar& bay = w.reg.get<Hangar>(e);
                if (bay.index >= o.type->hangars.size() || me.type->length_m > o.type->hangars[bay.index].most_m) continue;
                if (own && !own->lost && own != &bay) continue;  // everyone has a place of their own
                const double far = length(o.at - me.at) * (b && b->home.id == o.id ? 0.6 : 1);
                if (far >= least) continue;
                if (const auto m = mouth_of(w, o.id, bay)) { least = far; best = Home{&o, *m, &o.type->hangars[bay.index]}; }
            }
        }
        return best;
    }
    bool wants_home() const {
        const Berth* b = w.reg.try_get<Berth>(me.e);
        if (!b || big || !fc) return false;
        if (b->called) return true;
        if (b->home.id) if (const Hangar* bay = w.get<Hangar>(b->hangar.id); bay && bay->recall) return true;
        const Hull* hull = w.reg.try_get<Hull>(me.e);
        if (hull && hull->structure < rules.pilots.home_hull * hull->structure_max) return true;
        if (fc->rounds_max && fc->rounds * 50 < fc->rounds_max) return true;
        if (!me.rig->launchers.empty() && b->home.id) {  // all torpedoes gone, and a great ship still there to use more on
            for (const auto e : me.rig->launchers) if (const Launcher& l = w.reg.get<Launcher>(e); l.loaded || l.restock_s > 0) return false;
            const Seen* foe = find(p.foe.id);
            return foe && foe->type->radius_m > 60;
        }
        return false;
    }
    bool go_home() {
        Berth* b = w.reg.try_get<Berth>(me.e);
        if (!b) return false;
        const bool wants = wants_home();
        if (!wants) { if (p.doing == Doing::Landing) { b->asked = false; p.doing = Doing::Closing; } return false; }
        const auto home = nearest_home();
        if (!home) { b->asked = false; return false; }
        p.doing = Doing::Landing;
        b->asked = true;
        fc->firing = false;
        const Mouth& m = home->mouth;
        const DVec3 d = me.at - m.at;
        const double out = dot(d, m.out), aside = length(d - m.out * out), reach = home->kind->catch_m;
        // First to a place in front of the opening, then slowly closer until the tractor beam has it.
        DVec3 stage = m.at + m.out * (reach * 0.7 + (out < reach * 0.3 ? home->carrier->type->radius_m * 0.25 : 0));
        if (home->kind->doors_s > 0) {  // doors take their time: everyone waits in a place of their own, in a spiral round the first
            const u32 before = b->place;
            const double ring = std::min(reach * 0.5, 2.6 * me.type->radius_m * std::sqrt(double(before))), turn = before * 2.399963;
            const DVec3 x = normalized(cross(std::abs(m.out.y) < 0.8 ? DVec3{0, 1, 0} : DVec3{1, 0, 0}, m.out)), y = cross(m.out, x);
            stage = stage + x * (ring * std::cos(turn)) + y * (ring * std::sin(turn)) + m.out * (reach * (0.045 * (before % 8) - 0.15));  // and at eight heights
        }
        if (out < reach * 0.25) {  // behind the opening: round the carrier, not through it
            const DVec3 off = d - m.out * out, way = aside > 1 ? off * (1 / aside) : rotate(home->carrier->rot, std::abs(m.out.y) < 0.8 ? DVec3{0, 1, 0} : DVec3{1, 0, 0}), local = rotate(conjugate(home->carrier->rot), way);
            const ShipType& c = *home->carrier->type;
            const double clear = std::abs(local.x) * c.width_m * 0.5 + std::abs(local.y) * c.height_m * 0.5 + std::abs(local.z) * c.length_m * 0.5 + me.type->radius_m + 40;
            stage = m.at + way * std::max(aside, clear * 1.2) + m.out * (aside < clear ? out : reach * 0.7);
        } else if (home->kind->doors_s > 0) {  // a hangar may lie deep between other parts: if they are in the way, first out in front of it
            const DVec3 in = m.out * (-me.type->radius_m - 20);
            if (home->carrier->type->shape.first(local_of(*home->carrier, me.at + in), local_of(*home->carrier, stage + in))) stage = stage + m.out * std::max(200.0, home->carrier->type->radius_m * 0.6);
        }
        // Those who come home to the same place keep out of each other's way.
        DVec3 give{};
        double ease = 1;
        for (const Seen& o : all) {
            if (o.id == me.id || o.great || o.dead || o.side != me.side) continue;
            const DVec3 r = o.at - me.at, v = o.v - m.velocity;
            const double room = 1.5 * (me.type->radius_m + o.type->radius_m);
            if (length(r) > room + 400) continue;
            const double when = std::clamp(-dot(r, v) / std::max(1.0, dot(v, v)), 0.0, 8.0), miss = length(r + v * when);
            if (miss >= room) continue;
            const DVec3 side = miss > 0.5 ? (r + v * when) * (-1 / miss) : normalized(cross(r, DVec3{0.3, 1, 0.2})) * (me.id < o.id ? 1.0 : -1.0);
            give = give + side * (3 * (room - miss) / std::max(0.5, when));  // m/s to one side
            if (when > 0.2 && o.id < me.id) ease = std::min(ease, 0.25);  // the later one lets the other go first
        }
        if (home->kind->doors_s > 0) if (const DVec3 ahead = (me.v - home->carrier->v) * 2.5; length(ahead) > 10) {  // about to touch the carrier itself: away from it
            const DVec3 from = local_of(*home->carrier, me.at), on = rotate(conjugate(home->carrier->rot), ahead + normalized(ahead) * me.type->radius_m);
            if (const auto wall = home->carrier->type->shape.first(from, from + on)) { give = give + rotate(home->carrier->rot, normalized(to_double(wall->normal) * 2 + out_of(from, home->carrier->low, home->carrier->high))) * 60; ease = 0; }
        }
        const DVec3 to = stage - me.at;
        const double far = length(to), carried = dot(m.velocity, normalized(to));
        if (far > (home->kind->doors_s > 0 ? 6000 : 2500)) { weave(0.2); steer(to, 1); return true; }
        const DVec3 aside_mps = rotate(conjugate(me.rot), give);  // turning takes too long for this: with the side thrusters
        h.right = float(std::clamp(aside_mps.x / 8, -1.0, 1.0));
        h.up = float(std::clamp(aside_mps.y / 8, -1.0, 1.0));
        if (home->kind->doors_s > 0) {  // it may take a while: slow down in time, and stand still beside the opening
            const DVec3 want = m.velocity + to * (std::min({double(feel.speed_limit_mps), far * 0.28 * ease, std::sqrt(1.1 * std::max(1.0, double(feel.rev_mps2)) * far)}) / std::max(1.0, far)) + give;
            const double pace = length(want);
            steer(pace > 6 ? want : forward(me), pace > 6 ? pace / feel.speed_limit_mps : 0.0);
            if (far < 400) h.aim = to_float(pace > 6 ? want * (1 / pace) : forward(me));
            return true;
        }
        const double speed = std::clamp(carried + 30 + far * 0.22, 30.0, double(feel.speed_limit_mps));
        const bool near = out > 0 && aside < reach * 2;
        steer(to + m.velocity * std::min(3.0, far / 150), speed / feel.speed_limit_mps);
        if (near) h.aim = to_float(normalized(to * (1 / std::max(1.0, far)) + m.velocity * (1 / 150.0)));
        return true;
    }
    struct Piece { DVec3 out; double size, hurt; };  // of a hull: which way it faces, and how badly it is worn
    struct Wear { std::vector<Piece> hull; double bare[6]{}; DVec3 half; };  // bare: how much of the shield is missing on each side: energy, and holes in the net
    Wear wear_of(const Seen& o) const {
        Wear out;
        const DVec3 half = out.half = {o.type->width_m * 0.5, o.type->height_m * 0.5, o.type->length_m * 0.5};
        for (const auto e : o.rig->zones) {
            const Zone& z = w.reg.get<Zone>(e);
            const DVec3 mid = to_double((z.low + z.high) * 0.5f), size = to_double(z.high - z.low), way{mid.x / half.x, mid.y / half.y, mid.z / half.z};
            if (length(way) < 1e-3) continue;
            const double hold = z.structure / std::max(1e-6f, z.structure_max), plate = z.armour_max_mm > 0 ? z.armour_mm / z.armour_max_mm : 1;
            out.hull.push_back({normalized(way), std::cbrt(size.x * size.y * size.z) * std::cbrt(size.x * size.y * size.z), 1 - hold * (0.7 + 0.3 * plate)});
        }
        if (const Shield* s = w.reg.try_get<Shield>(o.e); s && s->strength > 0) {
            const float cell = rules.net.cell_size(o.type->radius_m);
            double holes[6]{};
            for (const NetCell& c : w.net) if (c.ship.id == o.id) holes[c.side] += (1 - c.whole) * 0.866 * cell * cell;
            const double area[6]{half.x * half.y * 4, half.x * half.y * 4, half.y * half.z * 4, half.y * half.z * 4, half.x * half.z * 4, half.x * half.z * 4};
            for (u32 k = 0; k < 6; ++k) {
                const u32 f = s->facings >= 6 ? k : s->facings == 2 ? (k == 1 ? 1 : 0) : 0;
                const double left = s->*Shield::kEnergy[f] / std::max(1e-6f, s->most(f));
                out.bare[k] = 1 - left * (1 - std::min(1.0, 3 * holes[k] / (area[k] * std::max(1u, s->layers))));
            }
        }
        return out;
    }
    bool shoot(const Seen& foe, DVec3 want) {
        const DVec3 to = foe.at - me.at, nose = forward(me);
        const double far = length(want), off = std::acos(std::clamp(dot(nose, normalized(want)), -1.0, 1.0)), edge = std::atan2(foe.type->radius_m * 0.5, far);
        fc->firing = far - foe.type->radius_m < 0.8 * gun->range_m && off < std::max(gun->swing_deg * kRad * 0.9, edge * 0.7) && !friend_ahead(nose, length(to));
        return fc->firing;
    }
    void break_off(DVec3 way, double seconds) {
        p.doing = Doing::BreakingOff;
        p.way = to_float(normalized(way));
        p.timer_s = float(seconds);
        ++p.run;
    }
    void dogfight(const Seen& foe) {
        const DVec3 spot = spot_on(foe), to = spot - me.at, nose = forward(me);
        const DVec3 want = lead(to, foe.v - me.v, gun->speed_mps);
        const bool great = foe.type->radius_m > 60;
        const double clear = distance_to_box(to_float(local_of(foe, me.at)), foe.type->low, foe.type->high), far = length(to), speed = length(me.v);
        fc->firing = false;
        if (p.doing == Doing::BreakingOff) {
            weave(0.6);
            steer(to_double(p.way), 1);
            if (great ? clear > rules.pilots.turn_back_m * (0.8 + 0.5 * double(me.id % 7) / 6) || p.timer_s <= 0 : p.timer_s <= 0) p.doing = Doing::Closing;
            return;
        }
        // Someone sits behind us and hits: turn away hard, unless we are about to shoot ourselves.
        const Seen* chaser = p.hurt_s < 1.5 ? find(p.hit_by.id) : nullptr;
        if (chaser && !chaser->dead && chaser->type->radius_m < 60 && dot(normalized(chaser->at - me.at), nose) < 0.2 && dot(normalized(to), nose) < 0.85) {
            const DVec3 side = rotate(me.rot, normalized(DVec3{dice(2) - 0.5, 0.2 + dice(3), 0.1}));
            break_off(nose * 0.3 + side, 1.8 + 1.5 * dice(4));
            return;
        }
        if (great && clear < rules.pilots.pass_m + speed * 0.9) {  // over the hull and out on the other side
            const DVec3 out = rotate(foe.rot, out_of(local_of(foe, me.at), foe.type->low, foe.type->high));
            const DVec3 along = nose - out * dot(nose, out), aside = cross(out, length(along) > 1e-3 ? normalized(along) : DVec3{1, 0, 0});
            break_off(out * 1.1 + (length(along) > 1e-3 ? normalized(along) : DVec3{}) + aside * (dice(5) - 0.5) + worn_side(foe) * (2.0 * rules.pilots.seek_worn), 14);  // a little towards the side that is worn
            return;
        }
        const double closing = -dot(normalized(foe.at - me.at), foe.v - me.v);
        if (!great && far < 60 + std::max(0.0, closing) * 0.6) {
            const DVec3 side = rotate(me.rot, normalized(DVec3{dice(2) - 0.5, dice(3) - 0.3, 0}));
            break_off(nose + side * 0.9, 1.6 + 1.6 * dice(4));
            return;
        }
        p.doing = far < gun->range_m ? Doing::Attacking : Doing::Closing;
        h.right = h.up = 0;
        if (great && far > 900) weave(0.35);  // on the way in, under its guns
        // Stay behind a small one instead of flying past it.
        const double chase = great || far > 1000 ? 1 : (std::max(0.0, dot(foe.v, nose)) + (far - 260) * 0.45) / feel.speed_limit_mps;
        steer(want, std::clamp(chase, 0.35, 1.0));
        h.aim = to_float(dot(h.aim, normalized(to_float(want))) > 0.995f ? normalized(want) : to_double(h.aim));
        shoot(foe, want);
    }
    // ---- how a great ship lies in a fight. See docs/04-control/ai/battle-pilots.md
    struct Lie { DVec3 nose, up; };
    static Lie lie_to(DVec3 way, double turn_deg, double up_deg, double roll_deg) {  // away from the line to the foe
        const DVec3 world_up = std::abs(way.y) < 0.95 ? DVec3{0, 1, 0} : DVec3{1, 0, 0}, right = normalized(cross(way, world_up)), up = cross(right, way);
        const DVec3 flat = way * std::cos(turn_deg * kRad) + right * std::sin(turn_deg * kRad), nose = flat * std::cos(up_deg * kRad) + up * std::sin(up_deg * kRad);
        const DVec3 side = normalized(cross(nose, world_up)), top = cross(side, nose);
        return {nose, top * std::cos(roll_deg * kRad) + side * std::sin(roll_deg * kRad)};
    }
    // How far the nose is turned to the right of a direction, -180 to 180 degrees, seen from above.
    double bearing_to(DVec3 way) const {
        const DVec3 nose = forward(me), up = lie_to(way, 0, 0, 0).up;
        return std::atan2(dot(cross(way, up), nose), dot(way, nose)) / kRad;
    }
    // Weighs the directions a ship could lie in: many guns on the foe; whole armour and shields towards those who shoot at it, and the
    // worn ones away from them; never the engines; a small outline; and no long turn for a small gain.
    void choose_lie(const Seen& foe, double too_far) {
        const auto& rules_p = rules.pilots;
        struct Threat { DVec3 way; double weight; };
        std::vector<Threat> threats;
        double sum = 0;
        for (const Seen& o : all) {
            if (o.dead || o.side == me.side || o.type->radius_m < 60 || !sees(o) || (o.id != foe.id && !o.hunts)) continue;
            const double far = length(o.at - me.at) - o.type->radius_m - me.type->radius_m;
            if (o.id != foe.id && far > 1.2 * o.type->gun_range_m) continue;
            threats.push_back({normalized(o.at - me.at), std::max(1.0, double(o.type->fire_power)) * std::clamp(2.5 - 1.5 * far / std::max(1.0, double(o.type->gun_range_m)), 0.02, 1.0)});
            sum += threats.back().weight;
        }
        const double reach = std::clamp(2.5 - 1.5 * (length(foe.at - me.at) - foe.type->radius_m - me.type->radius_m) / std::max(1.0, double(foe.type->gun_range_m)), 0.02, 1.0);  // far from its guns there is nothing to hide from
        for (Threat& t : threats) t.weight *= reach / std::max(1e-9, sum);
        const double care = rules_p.angle * me.type->caution, lies = bearing_to(normalized(foe.at - me.at));

        const Wear wear = wear_of(me);
        const auto& hull = wear.hull;
        const auto& bare = wear.bare;
        const DVec3 half = wear.half;
        struct Mount { TurretAxes axes; const TurretType* type; float highest; double strength; };
        std::vector<Mount> guns;
        double power = 0;
        const double far = length(foe.at - me.at) - foe.type->radius_m;
        const float tall = float(std::atan2(foe.type->radius_m * 0.3, std::max(1.0, far)) / kRad);  // they aim at parts of it that they can see
        for (const auto e : me.rig->turrets) {
            const Turret& t = w.reg.get<Turret>(e);
            if (t.health_frac <= 0 || t.index >= me.type->turrets.size()) continue;
            const TurretType& type = me.type->turrets[t.index];
            const TurretKind& kind = me.type->turret_kinds[type.kind];
            const WeaponType* one = kind.weapon.empty() ? nullptr : w.catalog->weapon(kind.weapon);
            if (!one) continue;
            const double strength = (one->pierce + one->blast + one->heat) / one->interval_s * double(kind.muzzles.size());
            power += strength;
            if (far < one->range_m) guns.push_back({turret_axes(t.up), &type, kind.highest_deg, strength});
        }
        const DVec3 way = normalized(foe.at - me.at);
        struct Side { Vec3 axis; float lock_deg = 0; u32 all = 0, loaded = 0; };  // tubes that point the same way: a ship may have some on either side
        std::vector<Side> sides;
        double tubes = 0;  // loaded, and the foe within reach: it may have to come round for a moment
        if (fc && p.missile_wait_s <= 0) {
            for (const auto e : me.rig->launchers) {
                const Launcher& l = w.reg.get<Launcher>(e);
                auto side = std::ranges::find_if(sides, [&](const Side& o) { return dot(o.axis, l.axis) > 0.999f; });
                if (side == sides.end()) { sides.push_back({l.axis}); side = sides.end() - 1; }
                ++side->all;
                if (const WeaponType* t = w.catalog->weapon(l.weapon); t && t->flight) side->lock_deg = t->flight->lock_deg;
                if (const WeaponType* t = w.catalog->weapon(l.weapon); t && l.health_frac > 0 && l.loaded && far < 0.85 * t->range_m) ++side->loaded;
            }
            std::erase_if(sides, [](const Side& o) { return !o.loaded || o.loaded * 3 < o.all * 2; });
            for (const Side& o : sides) tubes += o.loaded;
        }
        const DVec3 most{half.y * half.z, half.x * half.z, half.x * half.y};
        const double widest = length(most);
        auto worth = [&](double turn, double up, double roll) {
            const Lie lie = lie_to(way, turn, up, roll);
            const DVec3 right = cross(lie.nose, lie.up);
            auto seen = [&](DVec3 d) { return DVec3{dot(d, right), dot(d, lie.up), -dot(d, lie.nose)}; };  // in the ship's frame, if it lay so
            double score = 0;
            const Vec3 at = to_float(seen(way));
            for (const Mount& g : guns) {
                const float raise = std::asin(std::clamp(dot(at, g.axes.up), -1.f, 1.f)) / float(kRad);
                if (raise > g.highest || raise < -20) continue;
                if (arc_at(g.type->shot_free, std::atan2(dot(at, g.axes.side), dot(at, g.axes.ahead)) / float(kRad)) <= raise + tall) score += g.strength / std::max(1e-9, power);
            }
            for (const Threat& t : threats) {
                const DVec3 d = seen(t.way);
                double worn = 0, size = 0, open = 0;
                for (const Piece& z : hull) if (const double facing = dot(z.out, d); facing > 0) { worn += facing * z.size * z.hurt; size += facing * z.size; }
                const double share[6]{std::max(0.0, -d.z), std::max(0.0, d.z), std::max(0.0, -d.x), std::max(0.0, d.x), std::max(0.0, d.y), std::max(0.0, -d.y)};
                for (int k = 0; k < 6; ++k) open += share[k] * share[k] * bare[k];
                const double stern = std::clamp((d.z - 0.1) / 0.4, 0.0, 1.0);
                score -= t.weight * (care * (0.6 * worn / std::max(1e-9, size) + 0.4 * open) + rules_p.angle_stern * stern + rules_p.angle_small * (std::abs(d.x) * most.x + std::abs(d.y) * most.y + std::abs(d.z) * most.z) / widest);
            }
            if (tubes > 0) for (const Side& o : sides) {  // the share of its tubes that can fire like this
                const double off = std::acos(std::clamp(dot(to_double(at), to_double(o.axis)), -1.0, 1.0)) / kRad;
                score += rules_p.angle_tubes * o.loaded / tubes * std::clamp((o.lock_deg + 30 - off) / 34, 0.0, 1.0);
            }
            score += rules_p.angle_range * std::clamp(too_far, -1.0, 1.0) * dot(lie.nose, way);
            score -= rules_p.angle_turn * std::abs(turn - lies) / 180 + 0.05 * (std::abs(roll) / 40 + std::abs(up) / 20);
            return score;
        };
        double best = worth(p.lie_deg, p.lie_up_deg, p.lie_roll_deg) + rules_p.angle_keep;
        std::vector<std::pair<double, double>> turns;
        for (int turn = -120; turn <= 120; turn += 15) turns.emplace_back(-worth(turn, 0, 0), turn);
        std::ranges::sort(turns);
        for (size_t i = 0; i < 4; ++i)
            for (const double up : {0.0, -15.0, 15.0}) for (const double roll : {0.0, -20.0, 20.0, -40.0, 40.0})
                if (const double score = worth(turns[i].second, up, roll); score > best) { best = score; p.lie_deg = float(turns[i].second); p.lie_up_deg = float(up); p.lie_roll_deg = float(roll); }
    }
    void broadside(const Seen& foe) {
        const DVec3 to = foe.at - me.at, way = normalized(to);
        const double clear = distance_to_box(to_float(local_of(foe, me.at)), foe.type->low, foe.type->high) - me.type->radius_m * 0.6, best = std::max(400.0, double(rules.pilots.fight_share * me.type->gun_range_m));
        h.right = h.up = 0;
        if (rules.pilots.angle > 0) {
            // Where it would come to a stop if it began now: great ships take a kilometre or more.
            const double closing = dot(me.v - foe.v, way), stop = closing * std::abs(closing) / (2 * std::max(0.1, double(feel.rev_mps2)));
            const double too_far = (clear - stop - best) / best;
            if ((w.tick + me.id * 7) % std::max<u64>(1, u64(rules.pilots.angle_every_s / kDt)) == 0) {
                choose_lie(foe, too_far);
                // Rather on the side where the foe is worn; a mild wish that changes slowly, or two captains would circle each other for ever.
                const DVec3 worn = worn_side(foe), wish = worn - way * dot(worn, way);
                p.seek = p.seek + (to_float(wish) - p.seek) * std::min(1.f, rules.pilots.angle_every_s / std::max(0.1f, rules.pilots.seek_s));
            }
            const DVec3 seek = length(p.seek) > 0.1f ? to_double(p.seek) * double(rules.pilots.seek_worn) : DVec3{};
            // From one side to the other it goes past the bow, never past the engines.
            const double now = bearing_to(way), want = now * p.lie_deg < 0 && std::abs(now - p.lie_deg) > 130 ? std::copysign(20.0, now) : p.lie_deg;
            const Lie lie = lie_to(way, want, p.lie_up_deg, p.lie_roll_deg);
            // Slides nearer or away as well, whichever way it lies.
            const DVec3 drift = rotate(conjugate(me.rot), way * std::clamp(too_far * 1.5, -0.6, 0.6) + seek);
            h.right = float(drift.x);
            h.up = float(drift.y);
            p.doing = too_far > 0.25 ? Doing::Closing : Doing::Attacking;
            const double ahead = dot(lie.nose, way);
            steer(lie.nose, (too_far > 0 ? 0.4 + 0.6 * std::min(1.0, too_far * 2) * std::max(0.0, ahead) : ahead > 0.4 ? std::max(-0.6, too_far * 2) : 0.4) + dot(lie.nose, seek), lie.up, true);
            return;
        }
        if (clear > best * 1.25) { p.doing = Doing::Closing; steer(way, 1); return; }
        p.doing = Doing::Attacking;
        const double bearing = me.type->best_bearing_deg * kRad;
        if (bearing < 0.2) { steer(way, clear > best ? 0.4 : clear < best * 0.5 ? -0.5 : 0); return; }
        // Lay the ship so that the foe is at the angle most guns can reach, on the side that is nearer.
        const DVec3 up = rotate(me.rot, DVec3{0, 1, 0}), one = rotate(rotation(up * bearing), way), other = rotate(rotation(up * -bearing), way), nose = forward(me);
        DVec3 heading = dot(one, nose) > dot(other, nose) ? one : other;
        heading = normalized(heading + way * std::clamp((clear - best) / best, -0.6, 0.6));  // drift slowly nearer or away
        steer(heading, 0.4);
    }
    void flee(const Seen& nearest) {
        if (fc) fc->firing = false;
        DVec3 away;
        for (const Seen& o : all) {
            if (o.dead || o.side == me.side || !sees(o) || !(o.hunts || angry(o))) continue;
            const DVec3 d = me.at - o.at;
            const double far = std::max(50.0, length(d));
            if (far < rules.pilots.flee_m * 2) away = away + d * (1 / (far * far * far));
        }
        if (length(away) < 1e-12) away = me.at - nearest.at;
        const double far = length(nearest.at - me.at);
        // A ship whose guns only point ahead lets go of the engines now and then, turns round while it drifts on, and shoots.
        if (gun && angry(nearest) && far < gun->range_m * 0.7) {
            if (p.timer_s <= 0) { const bool back = p.doing == Doing::LookingBack; p.doing = back ? Doing::Fleeing : Doing::LookingBack; p.timer_s = back ? rules.pilots.run_s : rules.pilots.look_back_s; }
            if (p.doing == Doing::LookingBack) {
                const DVec3 want = lead(nearest.at - me.at, nearest.v - me.v, gun->speed_mps);
                steer(want, 0);
                h.aim = to_float(normalized(want));
                h.assist_translation = false;
                h.right = h.up = 0;
                shoot(nearest, want);
                return;
            }
        } else p.doing = Doing::Fleeing;
        if (big) h.right = h.up = 0; else weave(far < 2500 ? 0.6 : 0.2);
        steer(away, 1);
    }

    void fly() {
        p.missile_wait_s = std::max(0.f, p.missile_wait_s - float(kDt));
        if ((w.tick + me.id) % kThinkTicks == 0 || (p.foe.id && !find(p.foe.id))) {
            const Seen* foe = choose();
            if ((foe ? foe->id : 0) != p.foe.id) { p.foe = {foe ? foe->id : 0}; p.timer_s = 0; p.doing = Doing::Closing; p.lie_deg = p.lie_up_deg = p.lie_roll_deg = 0; p.seek = {}; p.spot_zone = -1; p.spot_run = p.run - 1; }
        }
        const Seen* foe = find(p.foe.id);
        if (foe && foe->dead) foe = nullptr;
        if (fc) { fc->adjust = true; fc->looking = false; fc->firing = false; fc->self_choose = SelfChoose::All; }
        lock(foe);
        if (foe && p.stance != Stance::Passive && !me.rig->hangars.empty())  // a carrier keeps its fighters out while there is somebody to fight
            for (const auto e : me.rig->hangars) if (Hangar& bay = w.reg.get<Hangar>(e); !bay.recall && !bay.lost && bay.index < me.type->hangars.size()) bay.wanted = bay.out < me.type->hangars[bay.index].most_out ? me.type->hangars[bay.index].most_out - bay.out : 0;
        if (foe && p.stance != Stance::Passive) use_missiles(*foe);
        if (dodge()) return;
        if (go_home()) return;
        const Seen* kept = task && (task->kind == OrderKind::Protect || task->kind == OrderKind::Circle) ? find(task->target.id) : nullptr;
        if (task && task->kind == OrderKind::Move) travel(foe);
        else if (kept && task->kind == OrderKind::Circle) circle(*kept, foe);
        else if (kept && (!foe || big || p.stance == Stance::Passive)) stay_beside(*kept, foe);
        else if (task && !foe) { if (!search()) wait(); }
        else if (!task && p.duty == Duty::Hold && p.stance != Stance::Passive) stay_at_post(foe);
        else if (!foe && p.duty == Duty::Hunt) { if (p.stance != Stance::Hostile || p.fire != FireRule::Free || !search()) wait(); }
        else if (!foe) { if (p.post_m > 0 && !big) wait(); else stay_at_post(nullptr); }
        else if (p.stance == Stance::Passive || (!gun && !(fc && me.type->armed()))) flee(*foe);
        else if (gun) dogfight(*foe);
        else broadside(*foe);
    }
};

}  // namespace

void run_pilots(World& w, Jobs& jobs) {
    std::vector<Seen> all;
    std::vector<u32> flown;
    bool any = false;
    for (const Rig& r : w.rigs()) if (const Pilot* p = w.reg.try_get<Pilot>(r.e); p && (p->stance != Stance::None || p->angry_s > 0 || p->hurt_s < 1e3f)) { any = true; break; }
    if (!any) return;
    std::unordered_map<u64, u32> after;
    for (const Rig& r : w.rigs()) {
        const Ship* s = w.reg.try_get<Ship>(r.e);
        const auto type = s ? w.catalog->ships.find(s->type) : w.catalog->ships.end();
        if (type == w.catalog->ships.end()) continue;
        const Transform& t = w.reg.get<Transform>(r.e);
        const Hull* hull = w.reg.try_get<Hull>(r.e);
        Pilot* p = w.reg.try_get<Pilot>(r.e);
        Seen one{r.id, r.e, &r, t.pos_m, w.reg.get<RigidBody>(r.e).velocity_mps, normalized(to_double(t.rot)), &type->second, s->side};
        one.dead = hull && hull->destroyed;
        one.low = type->second.low;
        one.high = type->second.high;
        one.reach = type->second.radius_m;
        one.great = type->second.radius_m > 60;
        if (w.in_hangar(r.e)) continue;
        if (hull && hull->lost()) {
            Vec3 low{1e9f, 1e9f, 1e9f}, high = low * -1.f;
            for (size_t i = 0; i < type->second.zones.size(); ++i) {
                if (hull->lost().has(u32(i))) continue;
                const ZoneBox& z = type->second.zones[i];
                low = {std::min(low.x, z.low.x), std::min(low.y, z.low.y), std::min(low.z, z.low.z)};
                high = {std::max(high.x, z.high.x), std::max(high.y, z.high.y), std::max(high.z, z.high.z)};
            }
            if (low.x < high.x) { one.low = low; one.high = high; one.reach = length(high - low) * 0.5f; }
            one.from = hull->from.id;
        }
        if (p) {
            p->angry_s = std::max(0.f, p->angry_s - float(kDt));
            p->hurt_s = std::min(1e3f, p->hurt_s + float(kDt));
            p->timer_s = std::max(0.f, p->timer_s - float(kDt));
            one.hunts = !one.dead && (p->manned || p->stance == Stance::Hostile || (p->stance == Stance::Neutral && p->angry_s > 0));
            if (p->stance != Stance::None && !p->manned && w.reg.all_of<Helm, Handling>(r.e)) {
                flown.push_back(u32(all.size()));
                if (p->foe.id && !one.dead && p->stance != Stance::Passive) ++after[p->foe.id];
            }
        }
        all.push_back(one);
    }
    // What each side sees, and the first order of each ship.
    std::map<std::string_view, std::vector<u8>> sight;
    for (const Seen& s : all) sight.try_emplace(s.side, std::vector<u8>(all.size()));
    for (const Contact& c : w.contacts) {
        if (c.now < Sight::Track) continue;
        const auto by = sight.find(c.side);
        const auto it = std::ranges::lower_bound(all, c.ship.id, {}, &Seen::id);
        if (by != sight.end() && it != all.end() && it->id == c.ship.id) by->second[size_t(it - all.begin())] = 1;
    }
    std::unordered_map<u64, std::pair<Order*, bool>> tasks;
    for (Order& o : w.orders) if (const auto [it, first] = tasks.try_emplace(o.ship.id, &o, false); !first) it->second.second = true;
    for (Seen& s : all) if (const auto n = after.find(s.id); n != after.end()) s.hunters = n->second;
    jobs.for_chunks(u32(flown.size()), 16, Priority::High, [&](u32, u32 begin, u32 end) {
        for (u32 i = begin; i < end; ++i) {
            const Seen& me = all[flown[i]];
            Pilot& p = w.reg.get<Pilot>(me.e);
            Helm& h = w.reg.get<Helm>(me.e);
            FireControl* fc = w.reg.try_get<FireControl>(me.e);
            if (me.dead) { if (h.engaged) { h = {}; if (fc) fc->firing = false; } continue; }
            if (!p.settled) { p.home = me.at; p.settled = true; }
            Cockpit c{w, all, me, p, h, fc, w.reg.get<Handling>(me.e), w.catalog->rules, nullptr, me.type->radius_m > 60};
            c.seen = &sight.find(me.side)->second;
            if (const auto t = tasks.find(me.id); t != tasks.end()) { c.task = t->second.first; c.more = t->second.second; }
            for (const auto g : me.rig->guns) if (const Gun& gun = w.reg.get<Gun>(g); fc && gun.health_frac > 0) { c.gun = w.catalog->weapon(gun.weapon); break; }
            c.fly();
        }
    });
}

}  // namespace ssg
