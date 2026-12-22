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
    bool dead{}, hunts{};  // hunts: shoots at others without being asked
    u32 hunters{};         // pilots that are after it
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
            if (o.id == me.id) continue;
            const DVec3 v = me.v - o.v;
            const double reach = o.type->radius_m + me.type->radius_m + room;
            if (length(o.at - me.at) > reach + (speed + length(o.v)) * look) continue;
            for (const double share : {0.15, 0.4, 1.0}) {
                const double t = look * share;
                const DVec3 there = local_of(o, me.at + (v * 0.5 + way * (speed * 0.5)) * t);
                const double gap = distance_to_box(to_float(there), o.type->low, o.type->high) - me.type->radius_m * (big ? 0.6 : 1.0) - room;
                if (gap >= room * 2) continue;
                push = push + rotate(o.rot, out_of(there, o.type->low, o.type->high)) * ((1 - gap / (room * 2)) * (1.2 - share) * 1.6);
                break;
            }
        }
        const double n = length(push);
        return n > 1e-9 ? normalized(way + push * (std::min(n, 4.0) / n)) : way;
    }
    void steer(DVec3 way, double throttle) {
        h.engaged = h.aiming = h.assist_rotation = h.assist_translation = h.assist_limiter = true;
        h.aim = to_float(clear_way(normalized(way)));
        h.pitch = h.yaw = h.forward = 0;
        h.throttle = float(std::clamp(throttle, -1.0, 1.0));
        // Great ships stay upright.
        h.roll = big ? std::clamp(float(rotate(me.rot, DVec3{1, 0, 0}).y) * 1.5f, -0.6f, 0.6f) : 0;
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
    const Seen* choose() {
        const Seen* best = nullptr;
        double least = p.stance == Stance::Passive ? std::max<double>(rules.pilots.flee_m, 0) : rules.pilots.sight_m;
        for (const Seen& o : all) {
            if (o.id == me.id || o.dead || o.side == me.side) continue;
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
        const double range = 1500 + 6.0 * me.type->radius_m;
        if (p.timer_s <= 0 || dot(to_double(p.way), to_double(p.way)) < 0.5) {  // another way every now and then, but never far from home
            p.timer_s = float(big ? 60 : 15);
            const double turn = 2 * kPi * dice(0);
            const DVec3 spot = p.home + DVec3{std::cos(turn), (dice(1) - 0.5) * 0.4, std::sin(turn)} * range;
            p.way = to_float(normalized(spot - me.at));
        }
        h.right = h.up = 0;
        steer(to_double(p.way), 0.25);
    }

    // The spot to shoot at: the ship, or on a great one a block of its hull that is still there, another on every run.
    DVec3 spot_on(const Seen& o) const {
        if (o.type->radius_m < 60) return o.at;
        const Hull* hull = w.reg.try_get<Hull>(o.e);
        const u32 n = u32(o.type->zones.size()), first = u32(random_unit(w.seed, me.id, Stream::AiChoice, p.run, 7) * n);
        for (u32 i = 0; i < n; ++i) {
            const u32 z = (first + i) % n;
            if (!hull || !(hull->gone >> z & 1)) return o.at + rotate(o.rot, to_double((o.type->zones[z].low + o.type->zones[z].high) * 0.5f));
        }
        return o.at;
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
            break_off(out * 1.1 + (length(along) > 1e-3 ? normalized(along) : DVec3{}) + aside * (dice(5) - 0.5), 14);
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
    void broadside(const Seen& foe) {
        const DVec3 to = foe.at - me.at, way = normalized(to);
        const double clear = distance_to_box(to_float(local_of(foe, me.at)), foe.type->low, foe.type->high) - me.type->radius_m * 0.6, best = std::max(400.0, double(rules.pilots.fight_share * me.type->gun_range_m));
        h.right = h.up = 0;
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
            if (o.dead || o.side == me.side || !(o.hunts || angry(o))) continue;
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
        if ((w.tick + me.id) % kThinkTicks == 0 || (p.foe.id && !find(p.foe.id))) {
            const Seen* foe = choose();
            if ((foe ? foe->id : 0) != p.foe.id) { p.foe = {foe ? foe->id : 0}; p.timer_s = 0; p.doing = Doing::Closing; }
        }
        const Seen* foe = find(p.foe.id);
        if (foe && foe->dead) foe = nullptr;
        if (fc) { fc->adjust = true; fc->looking = false; fc->firing = false; fc->self_choose = SelfChoose::All; }
        lock(foe);
        if (!foe) wait();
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
        Seen one{r.id, r.e, &r, t.pos_m, w.reg.get<RigidBody>(r.e).velocity_mps, normalized(to_double(t.rot)), &type->second, s->side, hull && hull->destroyed};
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
            for (const auto g : me.rig->guns) if (const Gun& gun = w.reg.get<Gun>(g); fc && gun.health_frac > 0) { c.gun = w.catalog->weapon(gun.weapon); break; }
            c.fly();
        }
    });
}

}  // namespace ssg
