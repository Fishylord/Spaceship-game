// Guided missiles and torpedoes: how they are sent off, find their way, run dry, miss and hit.
// A missile has a motor that pushes along its body and a tank that empties. It turns by swinging its nozzle, which needs the motor to burn,
// or by jets on its sides, or in air by its fins; a heavy one with none of these goes where it was sent. Nothing bends its path for free,
// so the faster it is the wider it turns, and one that has shot past its target seldom comes back.
// See docs/02-simulation/weapons/guided-weapons.md.
#include "sim/world.h"

namespace ssg {
namespace {
constexpr double kDt = kTickSeconds, kPi = 3.14159265358979323846, kRad = kPi / 180;
constexpr size_t kMostMissiles = 2000;
constexpr u32 kOwnerSafeTicks = 300;
constexpr float kHatchStaysS = 6;  // open after the last missile
constexpr double kClearOfOwnM = 35;  // room a missile leaves between itself and the ship it came from
constexpr u32 kLookRoundTicks = 6;

DVec3 flat(DVec3 v, DVec3 along) { return v - along * dot(v, along); }
DVec3 at_most(DVec3 v, double most) { const double n = length(v); return n > most ? v * (most / n) : v; }
}  // namespace

// The direction nearest to the wanted one that does not lead through the ship the missile came from. Zero: the wanted one is free.
Vec3 Battle::way_round(const Body& own, const Missile& m, DVec3 wanted, double far) const {
    const DQuat in = conjugate(own.rot1);
    const DVec3 from = rotate(in, m.pos_m - own.at1), aim = rotate(in, wanted);
    const double reach = std::min(far, 2.2 * own.type->radius_m);
    auto free = [&](DVec3 d) {
        const DVec3 a = normalized(cross(d, std::abs(d.y) < 0.9 ? DVec3{0, 1, 0} : DVec3{1, 0, 0})), b = cross(a, d);
        for (const DVec3 off : {DVec3{}, b * kClearOfOwnM, b * -kClearOfOwnM, a * kClearOfOwnM, a * -kClearOfOwnM}) if (own.type->first(from + off, from + off + d * reach, own.now)) return false;
        return true;
    };
    if (free(aim)) return {};
    const DVec3 a = normalized(cross(aim, std::abs(aim.y) < 0.9 ? DVec3{0, 1, 0} : DVec3{1, 0, 0})), b = cross(a, aim);
    for (const double off : {10.0, 20.0, 32.0, 46.0, 62.0, 80.0, 100.0}) for (int k = 0; k < 8; ++k) {
        const double turn = k * kPi / 4;
        const DVec3 d = aim * std::cos(off * kRad) + (b * std::cos(turn) + a * std::sin(turn)) * std::sin(off * kRad);
        if (free(d)) return to_float(rotate(own.rot1, d));
    }
    const DVec3 on = m.velocity_mps - own.move->velocity;  // still too close to the hull: on as it left the tube
    return length(on) > 1 ? to_float(normalized(on)) : m.nose;
}

// One tick of one missile: what it sees, what it wants, and what its motor and jets can give.
void Battle::steer(Missile& m, const WeaponType& t) const {
    const MissileFlight& f = *t.flight;
    ++m.age;
    m.push = 0;
    m.jets = {};
    const DVec3 nose = to_double(m.nose);
    const double air = w_.air, speed = length(m.velocity_mps);
    DVec3 accel;
    if (air > 0 && speed > 1) {  // drag, more of it when it flies askew; and lift from flying askew, which is how fins bend a path
        const DVec3 way = m.velocity_mps * (1 / speed);
        const double askew = 1 - dot(nose, way) * dot(nose, way);
        accel = accel - way * (f.drag * air * speed * speed * (1 + 6 * askew));
        if (f.fin_dps > 0) accel = accel + flat(nose, way) * (f.drag * 14 * air * speed * speed);
    }
    if (m.age * kDt < f.eject_s) { m.velocity_mps = m.velocity_mps + accel * kDt; return; }

    const Body* goal = m.target.id ? body_of(m.target.id) : nullptr;
    if (goal && w_.reg.get<Hull>(goal->rig->e).destroyed) goal = nullptr;
    DVec3 to, los = nose, v;
    bool sees = false;
    if (goal) {
        if (m.zone >= 0 && goal->now.gone.has(u32(m.zone))) m.zone = -1;
        to = goal->at1 + (m.zone >= 0 ? rotate(goal->rot1, to_double(m.spot)) : goal->move->at1 - goal->at1) - m.pos_m;
        v = goal->move->velocity - m.velocity_mps;
        if (m.zone >= 0) v = v + cross(goal->move->spin, m.pos_m + to - goal->move->at1);
        const double far = std::max(1e-3, length(to)), edge = std::atan2(double(goal->type->radius_m) * (m.zone >= 0 ? 0.3 : 0.5), far);
        los = to * (1 / far);
        sees = far - goal->type->radius_m < f.see_m && std::acos(std::clamp(dot(nose, los), -1.0, 1.0)) - edge < f.see_deg * kRad;
    }
    // Its own ship may be in between: then it is led round, by the antennae of that ship, whatever its own seeker sees.
    const Body* own = goal ? body_of(m.owner.id) : nullptr;
    if (!own || own->type->radius_m < 60 || length(m.pos_m - own->at1) > 1.6 * own->type->radius_m) m.round = {};
    else if ((m.age + u32(m.id)) % kLookRoundTicks == 0 || m.age * kDt < f.eject_s + kDt) m.round = way_round(*own, m, los, length(to));
    const bool rounding = length(m.round) > 0.5f;
    if (rounding) { los = to_double(m.round); v = own->move->velocity - m.velocity_mps; sees = true; }
    m.lost_s = sees ? 0 : m.target.id || m.lost_s > 0 ? m.lost_s + float(kDt) : 0;
    if (!sees && m.lost_s > f.remember_s) m.target = {};  // it has given up: from now on it is a rocket

    // What it wants: speed towards the target, and no movement of the target across its view. That is proportional navigation.
    DVec3 across, wanted_nose = nose;
    double along = 0;
    if (sees) {
        const double far = length(to), closing = -dot(v, los);
        along = std::clamp((t.speed_mps - dot(m.velocity_mps, los)) * 2.0, 0.0, double(f.thrust_mps2));
        across = !rounding && closing > 0.25 * t.speed_mps ? cross(cross(to, v) * (1 / (far * far)), los) * (f.lead * closing) : flat(v, los) * 1.5;
        across = at_most(across, f.thrust_mps2 * 1.5 + f.jet_mps2);
    } else if (m.target.id || m.age * kDt < f.eject_s + 1 + t.speed_mps / f.thrust_mps2) along = std::clamp((t.speed_mps - speed) * 2.0, 0.0, double(f.thrust_mps2));  // blind, or never aimed: straight on
    DVec3 jets;
    if (m.fuel_s > 0 && f.jet_mps2 > 0) { jets = at_most(flat(across, nose), f.jet_mps2); across = across - jets; }
    if (sees) {
        // The motor has to be pointed to where the push should go. The seeker is in the nose, so it cannot turn too far away from the target.
        const DVec3 push = los * std::max(along, 0.12 * f.thrust_mps2) + across;
        wanted_nose = normalized(push);
        const double off = std::acos(std::clamp(dot(wanted_nose, los), -1.0, 1.0)), most = std::max(0.0, std::min(80.0, f.see_deg - 8.0)) * kRad;
        if (off > most && off > 1e-6) wanted_nose = normalized(los * std::cos(most) + normalized(flat(wanted_nose, los)) * std::sin(most));
    }
    const DVec3 axis = cross(nose, wanted_nose);
    const double sine = length(axis), turn = std::atan2(sine, dot(nose, wanted_nose));
    double push = 0;
    if (m.fuel_s > 0) {
        push = std::clamp(dot(los * along + across, nose) / f.thrust_mps2, 0.0, 1.0);
        if (turn > 60 * kRad) push = 0;                                                              // first round, then go
        if (turn > 1.5 * kRad && f.jet_dps <= 0 && f.vector_dps > 0) push = std::max(push, 0.4);     // no jets: the nozzle only turns it while the motor burns
    }
    m.push = float(push);
    if (f.jet_mps2 > 0) m.jets = to_float(jets * (1 / f.jet_mps2));

    // Turning, by whatever it has for that. With nothing it keeps the turn it has, which the last push has almost stopped.
    const double bite = f.fin_dps * air * std::min(1.5, speed * speed / (double(t.speed_mps) * t.speed_mps));
    const double rate = ((m.fuel_s > 0 ? f.jet_dps : 0) + f.vector_dps * std::min(1.0, push * 2) + bite) * kRad;
    if (rate > 1e-6) {
        const double power = rate / std::max(0.02f, f.turn_s);
        const DVec3 want = sine > 1e-9 ? axis * (std::min(rate, std::min(std::sqrt(2 * power * turn) * 0.8, turn / (3 * kDt))) / sine) : DVec3{};
        m.turn_radps = m.turn_radps + to_float(at_most(want - to_double(m.turn_radps), power * kDt));
    }
    if (const double w = length(m.turn_radps); w > 1e-7) m.nose = normalized(to_float(rotate(rotation(to_double(m.turn_radps) * kDt), nose)));
    m.velocity_mps = m.velocity_mps + (accel + to_double(m.nose) * (push * f.thrust_mps2) + jets) * kDt;
    m.fuel_s = std::max(0.f, m.fuel_s - float(kDt * (push + length(jets) / f.thrust_mps2)));
}

void Battle::run_missiles() {
    if (w_.missiles.empty()) return;
    jobs_.for_chunks(u32(w_.missiles.size()), 16, Priority::High, [&](u32, u32 begin, u32 end) {
        for (u32 i = begin; i < end; ++i) if (const WeaponType* t = w_.catalog->weapon(w_.missiles[i].weapon); t && t->flight && w_.missiles[i].hp > 0) steer(w_.missiles[i], *t);
    });
    const auto strikes = jobs_.collect<Strike>(u32(w_.missiles.size()), 16, Priority::High, [&](u32 begin, u32 end, std::vector<Strike>& out) {
        for (u32 i = begin; i < end; ++i) {
            const Missile& m = w_.missiles[i];
            const WeaponType* t = w_.catalog->weapon(m.weapon);
            if (!t || m.hp <= 0) continue;
            Strike best;
            best.touch.when = 2;
            for (u32 b = 0; b < bodies_.size(); ++b) {
                const Body& o = bodies_[b];
                if (o.rig->id == m.owner.id && m.age < kOwnerSafeTicks) continue;
                const DVec3 from = rotate(conjugate(o.rot0), m.pos_m - o.at0), to = rotate(conjugate(o.rot1), m.pos_m + m.velocity_mps * kDt - o.at1), path = to - from;
                const double long2 = dot(path, path), closest = long2 > 0 ? std::clamp(-dot(from, path) / long2, 0.0, 1.0) : 0, miss = length(from + path * closest), ball = o.type->radius_m;
                if (miss > ball + t->proximity_m) continue;
                if (const auto hit = touch(o, from, to); hit && hit->when < best.touch.when) best = {i, b, *hit, from + path * hit->when, normalized(path), false};
                // Close enough, and about to fly past: it goes off here. Not next to its own.
                if (t->proximity_m > 0 && ball < 60 && closest > 0 && closest < 1 && closest < best.touch.when && miss < t->proximity_m + 0.4 * ball && w_.reg.get<Ship>(o.rig->e).side != m.side && !w_.reg.get<Hull>(o.rig->e).destroyed)
                    best = {i, b, {closest, {}, 0}, from + path * closest, normalized(path), true};
            }
            if (best.touch.when <= 1) out.push_back(best);
        }
    });
    for (const Strike& s : strikes) {
        Missile& m = w_.missiles[s.shot];
        const Body& body = bodies_[s.body];
        blow_up(m, *w_.catalog->weapon(m.weapon), &body, s.early ? nullptr : &s.touch, s.early ? body.at0 + (body.at1 - body.at0) * s.touch.when + rotate(body.rot1, s.at) : s.at, s.along);
        m.hp = -1;
        m.age = ~0u;
    }
    for (Missile& m : w_.missiles) {
        if (m.age == ~0u) continue;
        const WeaponType* t = w_.catalog->weapon(m.weapon);
        if (!t || !t->flight) { m.age = ~0u; continue; }
        m.pos_m = m.pos_m + m.velocity_mps * kDt;
        const bool shot = m.hp <= 0, old = m.age * kDt > t->flight->life_s || m.lost_s > t->flight->remember_s + w_.catalog->rules.missiles.give_up_s;
        if (!shot && !old) continue;
        w_.flashes.push_back({Flash::Burst, 0, m.pos_m, m.nose, to_float(m.velocity_mps * (shot ? 0.3 : 0.6)), t->blast_radius_m * (shot ? 0.35f : 0.2f), shot ? 1.f : 0.5f, t->colour});
        if (old && !shot) w_.emit("missile.spent", m.owner.id, {{"weapon", t->id}});
        m.age = ~0u;
    }
    std::erase_if(w_.missiles, [](const Missile& m) { return m.age == ~0u; });
}

// at: where it touches the hull, in the frame of the body; or, without a touch, the place in the system where its fuse fires.
void Battle::blow_up(const Missile& m, const WeaponType& t, const Body* body, const Touch* touch, DVec3 at, DVec3 along) {
    if (FireControl* f = w_.find_part<FireControl>(m.owner.id)) ++f->hits;
    if (!touch) {
        const Shot as{m.id, m.owner, t.code, 0, 0, at, m.velocity_mps};
        burst(body, at, m.velocity_mps, t, as, 1);
        w_.emit("missile.hit", body->rig->id, {{"by", w_.path_of(m.owner.id)}, {"weapon", t.id}, {"direct", false}});
        return;
    }
    const auto [harm, through] = between(m.owner.id, *body);
    const auto& type = w_.catalog->rules.types[size_t(t.type)];
    const float shields = [&] { const Shield* s = w_.reg.try_get<Shield>(body->rig->e); return s ? s->*Shield::kEnergy[facing_of(*body, *s, at)] : 0.f; }(), hull = w_.reg.get<Hull>(body->rig->e).structure;
    hurt(*body, at, along, *touch, {t.type, t.pierce, t.blast, t.heat, t.penetration_mm, t.depth_m, t.blast_radius_m, t.fuse_depth_m, type.shield * t.shield, type.rip * t.rip, t.colour, harm, through, t.layers}, m.owner.id);
    w_.flashes.push_back({Flash::Burst, body->rig->id, at, touch->normal, {}, t.blast_radius_m, 1.5f, t.colour});
    const Shield* s = w_.reg.try_get<Shield>(body->rig->e);
    w_.emit("missile.hit", body->rig->id, {{"by", w_.path_of(m.owner.id)}, {"weapon", t.id}, {"direct", true}, {"zone", body->type->zones[touch->zone].id}, {"shield_lost", std::round(shields - (s ? s->*Shield::kEnergy[facing_of(*body, *s, at)] : 0.f))},
                                        {"hull_lost", std::round(hull - w_.reg.get<Hull>(body->rig->e).structure)}});
}

// The tubes of one ship: what its seekers see, new missiles from the magazine, and those that are to be sent off now.
void Battle::launch(const Body& me, FireControl& fc, const Body* target) {
    const DQuat rot = me.rot1;
    const Hull& hull = w_.reg.get<Hull>(me.rig->e);
    bool magazine = false, any = false;
    for (const auto e : me.rig->modules) if (const Module& k = w_.reg.get<Module>(e); k.kind == ModuleKind::Magazine) { any = true; magazine |= k.health_frac > 0; }
    fc.salvo_s = std::max(0.f, fc.salvo_s - float(kDt));
    u32 ready[33]{};                  // loaded tubes that see the target, behind each hatch; the last: without one
    auto group = [](const Launcher& l) { return l.hatch >= 0 && l.hatch < 32 ? u32(l.hatch) : 32u; };
    Launcher* best = nullptr;
    const WeaponType* best_weapon = nullptr;
    entt::entity best_e = entt::null;
    bool seen = false, some = false;  // some: at least one tube is loaded and points the right way
    u32 needed = 0;                   // which hatches a missile waits for
    // Whether a tube has the target in front of it. Tubes that point the same way share the answer.
    Vec3 last_axis;
    const WeaponType* last_weapon = nullptr;
    bool last_sees = false;
    auto sees = [&](const Launcher& tube, const WeaponType& t) {
        if (&t == last_weapon && tube.axis.x == last_axis.x && tube.axis.y == last_axis.y && tube.axis.z == last_axis.z) return last_sees;
        last_axis = tube.axis;
        last_weapon = &t;
        const DVec3 d = target->move->at1 - me.move->at1, way = rotate(rot, to_double(tube.axis));
        const double far = std::max(1.0, length(d)), edge = std::atan2(target->type->radius_m * 0.4, far);
        return last_sees = far - target->type->radius_m < t.range_m && std::acos(std::clamp(dot(d, way) / far, -1.0, 1.0)) - edge < t.flight->lock_deg * kRad;
    };
    bool best_sees = false;
    for (const auto e : me.rig->launchers) {
        Launcher& tube = w_.reg.get<Launcher>(e);
        const WeaponType* t = w_.catalog->weapon(tube.weapon);
        tube.wait_s = std::max(0.f, tube.wait_s - float(kDt));
        if (!t || !t->flight || tube.health_frac <= 0 || hull.destroyed) continue;
        if (tube.loaded < tube.most && tube.restock_s > 0 && (magazine || !any)) {
            tube.restocked_s += float(kDt) * hull.power;
            if (tube.restocked_s >= tube.restock_s) { tube.restocked_s = 0; ++tube.loaded; }
        }
        const bool faces = target && sees(tube, *t);
        seen |= faces;  // the target has to stay in front of the tubes for a while
        if (!tube.loaded) continue;
        some |= faces;
        if (faces) ++ready[group(tube)];
    }
    for (const auto e : me.rig->launchers) {  // one that sees it, then from the side with more left, so that both sides fire in turn; then the fullest
        Launcher& tube = w_.reg.get<Launcher>(e);
        const WeaponType* t = w_.catalog->weapon(tube.weapon);
        if (!t || !t->flight || tube.health_frac <= 0 || hull.destroyed || !tube.loaded || tube.wait_s > 0) continue;
        const bool faces = target && sees(tube, *t);
        if (best) {
            if (faces != best_sees) { if (best_sees) continue; }
            else if (faces && ready[group(tube)] != ready[group(*best)]) { if (ready[group(tube)] < ready[group(*best)]) continue; }
            else if (tube.loaded <= best->loaded) continue;
        }
        best = &tube; best_weapon = t; best_e = e; best_sees = faces;
    }
    if (seen && !best_sees) {  // only from the side that sees it: the others would have to fly round their own ship
        best = nullptr;
        if (!some) fc.launch = 0;
    }
    if (target && !seen && best && best->hatch >= 0) { best = nullptr; fc.launch = 0; }  // no side can turn to it: great salvos are not thrown away
    u32 sides = 0;  // how many groups of tubes can fire now
    for (const u32 n : ready) sides += n > 0;
    if (fc.launch && !hull.destroyed && best && best->hatch >= 0) {
        needed |= 1u << best->hatch;
        if (best_sees) for (u32 i = 0; i < 32; ++i) if (ready[i] && ready[i] + fc.launch > ready[group(*best)]) needed |= 1u << i;  // its turn comes in this salvo
    }
    for (const auto e : me.rig->hatches) {
        TubeHatch& h = w_.reg.get<TubeHatch>(e);
        if (hull.destroyed || h.index >= me.type->tube_hatches.size()) continue;
        const HatchType& kind = me.type->tube_hatches[h.index];
        h.idle_s = needed >> h.index & 1 ? 0.f : std::min(1e3f, h.idle_s + float(kDt));
        const bool open = h.held || h.idle_s < kHatchStaysS;
        const float was = h.open;
        h.open = std::clamp(h.open + float(open ? kDt : -kDt) / kind.open_s, 0.f, 1.f);
        if (was <= 0 && h.open > 0) w_.emit("tubes.opening", me.rig->id, {{"hatch", kind.id}});
        if (was > 0 && h.open <= 0) w_.emit("tubes.shut", me.rig->id, {{"hatch", kind.id}});
        if (best && best->hatch == i32(h.index) && h.open < 0.95f) best_weapon = nullptr;  // not far enough open yet
    }
    fc.seeker_s = seen && fc.track_s > 0 ? std::min(1000.f, fc.seeker_s + float(kDt)) : 0;
    if (hull.destroyed) fc.launch = 0;
    if (!fc.launch || fc.salvo_s > 0) return;
    if (!best) { if (std::ranges::none_of(me.rig->launchers, [&](entt::entity e) { const Launcher& l = w_.reg.get<Launcher>(e); return l.health_frac > 0 && l.loaded > 0; })) fc.launch = 0; return; }
    if (!best_weapon) return;
    --fc.launch;
    if (w_.missiles.size() >= kMostMissiles) return;
    const MissileFlight& f = *best_weapon->flight;
    --best->loaded;
    best->wait_s = best_weapon->interval_s;
    fc.salvo_s = std::clamp(best_weapon->interval_s * 0.15f, 0.12f, 1.f) / float(std::max(1u, sides));
    const DVec3 way = rotate(rot, to_double(best->axis)), arm = rotate(rot, to_double(best->pos_m) - me.move->com_m);
    Missile m;
    m.owner = {me.rig->id};
    m.side = w_.reg.get<Ship>(me.rig->e).side;
    m.weapon = best_weapon->code;
    m.pos_m = me.move->at1 + arm;
    m.velocity_mps = me.move->velocity + cross(me.move->spin, arm) + way * double(f.eject_mps);
    m.nose = to_float(way);
    m.fuel_s = f.burn_s;
    m.hp = f.hp;
    if (target && fc.seeker_s >= f.lock_s) {
        m.target = {target->rig->id};
        if (target->type->radius_m > 60) {  // a great ship is not hit in general, but somewhere
            const DQuat to = conjugate(target->rot1);
            const DVec3 eye = rotate(to, me.move->at1 - target->at1);
            const Pilot* p = w_.reg.try_get<Pilot>(me.rig->e);
            if (p && !p->manned && p->stance != Stance::None && p->foe.id == target->rig->id && p->spot_zone >= 0) { m.zone = p->spot_zone; m.spot = p->spot; }
            else {
                const DVec3 look = fc.looking && length(fc.look) > 1 ? looked_at(me, fc) : way * (length(target->move->at1 - me.move->at1) + target->type->radius_m);
                if (const auto wall = touch(*target, eye, eye + rotate(to, look) * 1.05)) { m.zone = i32(wall->zone); m.spot = to_float(eye + rotate(to, look) * (1.05 * wall->when)); }
                else if (const auto s = pick_section(w_, *target->rig, *target->type, target->now, eye, me.rig->id, u32(w_.tick), 0.4f)) { m.zone = i32(s->zone); m.spot = s->spot; }
            }
        }
    }
    w_.flashes.push_back({Flash::Muzzle, me.rig->id, to_double(best->pos_m), best->axis, {}, best_weapon->width_m * 6, 0, best_weapon->colour, best_weapon->code});
    w_.emit("missile.launched", me.rig->id, {{"weapon", best_weapon->id}, {"tube", w_.reg.get<Name>(best_e).id}, {"target", m.target.id ? w_.path_of(m.target.id) : ""}, {"left", best->loaded}});
    ++fc.shots;
    w_.send_off(std::move(m));
}

}  // namespace ssg
