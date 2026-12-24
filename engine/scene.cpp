#include "engine/scene.h"
#include "sim/motion.h"

namespace ssg {

SceneFeed::SceneFeed(Access& access) : access_(access) {
    access_.on_state = [this] { write(); };
}
SceneFeed::~SceneFeed() { access_.on_state = [] {}; }

constexpr u64 kTrailTicks = 6;       // a point of a missile's trail every tenth of a second
constexpr double kDriftS = 0.7;       // smoke soon stops following the ship it came from, or it would hang on its nose like a beam
constexpr double kTrailSettlesS = 2;  // then points that a straight line can do without are left out

// The trails of all missiles, also of those that are gone.
void SceneFeed::leave_trails(Scene& s, u64 before) {
    const World& w = access_.world;
    const double now = double(w.tick) * kTickSeconds, lasts = w.catalog->rules.missiles.trail_s;
    if ((before != ~u64(0) && w.tick < before) || w.swept != swept_) trails_.clear();  // a saved battle was loaded, or everything was removed
    swept_ = w.swept;
    if (w.tick != before) {
        const double still = before < w.tick ? std::exp(-double(w.tick - before) * kTickSeconds / kDriftS) : 1;
        for (auto& [id, t] : trails_) {
            t.shown.origin = t.shown.origin + t.shown.drift * (kDriftS * (1 - still));
            t.shown.drift = t.shown.drift * still;
        }
        const bool mark = w.tick / kTrailTicks != before / kTrailTicks;
        for (const Missile& m : w.missiles) {
            const WeaponType* type = w.catalog->weapon(m.weapon);
            if (!type || !type->flight) continue;
            const auto [it, fresh] = trails_.try_emplace(m.id);
            SceneTrail& t = it->second.shown;
            const DVec3 tail = m.pos_m - to_double(m.nose) * double(type->flight->body_m * 0.5f);
            if (fresh) t = {m.id, m.owner.id, m.weapon, nullptr, tail, m.velocity_mps - to_double(m.nose) * double(type->flight->eject_mps), {}};
            it->second.tail = {tail - t.origin, now, m.push > 0.05f, false};
            if (fresh || mark) t.points.insert(t.points.begin(), it->second.tail);
        }
        for (auto& [id, trail] : trails_) {
            SceneTrail& t = trail.shown;
            if (t.missile && !w.missile(id)) { t.missile = 0; t.points.insert(t.points.begin(), trail.tail); }  // it hit, or gave up: the line ends where it was
            auto& p = t.points;
            for (size_t i = p.size() > 2 ? p.size() - 2 : 0; i >= 1; --i) {
                if (p[i].settled || now - p[i].born_s < kTrailSettlesS) continue;
                p[i].settled = true;
                const TrailPoint &old = p[i + 1], &young = p[i - 1];
                if (old.burnt != p[i].burnt || young.burnt != p[i].burnt || young.born_s - old.born_s > 1) continue;
                const DVec3 line = young.at - old.at, to = p[i].at - old.at;
                if (length(to - line * (dot(to, line) / std::max(1e-9, dot(line, line)))) < 0.5) p.erase(p.begin() + std::ptrdiff_t(i));
            }
            while (!p.empty() && now - p.back().born_s > lasts) p.pop_back();
        }
        std::erase_if(trails_, [](const auto& t) { return !t.second.shown.missile && t.second.shown.points.size() < 2; });
    }
    s.trails.clear();
    for (const auto& [id, t] : trails_) if (const WeaponType* type = w.catalog->weapon(t.shown.weapon)) { s.trails.push_back(t.shown); s.trails.back().type = type; }
}

void SceneFeed::write() {  // simulation thread
    const World& w = access_.world;
    const bool ticked = w.tick != tick_;
    if (ticked) { before_.swap(now_); now_.clear(); }
    const bool step = w.tick == tick_ + 1;  // after a jump there is nothing to blend from
    const u64 before = tick_;
    tick_ = w.tick;
    std::unordered_map<u64, bool> touched;
    if (ticked) for (const Move& m : w.last_moves()) if (m.touched) touched[m.id] = true;

    Scene& s = buffer_.back();
    s.tick = w.tick;
    s.made_s = seconds_since_start();
    s.input_s = access_.newest_input_s;
    s.paused = access_.clock.paused;
    s.speed = access_.clock.speed;
    s.achieved = access_.clock.achieved;
    s.catalog = w.catalog;
    { std::scoped_lock lock(mutex_); s.eyes = eyes_; }
    size_t n = 0;
    std::unordered_map<u64, size_t> where;
    std::unordered_map<u64, float> thrust;
    for (const auto& [id, e] : w.ordered()) {
        const Ship* ship = w.reg.try_get<Ship>(e);
        if (ship) {
            const auto type = w.catalog->ships.find(ship->type);
            if (type == w.catalog->ships.end()) continue;
            if (n == s.ships.size()) s.ships.emplace_back();
            SceneShip& o = s.ships[n];
            where[id] = n++;
            const auto& t = w.reg.get<Transform>(e);
            const auto& b = w.reg.get<RigidBody>(e);
            const auto old = before_.find(id);
            const bool blend = (step || !ticked) && old != before_.end();
            o.id = id;
            o.path = w.path_of(id);
            o.type = &type->second;
            o.side = ship->side;
            const Pilot* pilot = w.reg.try_get<Pilot>(e);
            o.stance = pilot ? pilot->stance : Stance::None;
            o.doing = pilot ? pilot->doing : Doing::Waiting;
            o.manned = pilot && pilot->manned;
            const Berth* berth = w.reg.try_get<Berth>(e);
            o.berth = berth ? berth->phase : BerthPhase::Out;
            o.inside = o.berth == BerthPhase::Inside && !o.manned;  // the player's ship waits in the opening
            o.foe = pilot && pilot->foe.id ? w.path_of(pilot->foe.id) : "";
            o.pos1 = t.pos_m;
            o.rot1 = t.rot;
            o.pos0 = blend ? old->second.first : t.pos_m;
            o.rot0 = blend ? old->second.second : t.rot;
            now_[id] = {t.pos_m, t.rot};
            o.velocity = b.velocity_mps;
            o.spin_radps = rotate(t.rot, b.turn_rate_radps);
            const Mass* m = w.reg.try_get<Mass>(e);
            o.com_m = m ? m->com_m : Vec3{};
            o.touched = touched.contains(id);
            o.engines.clear();
            o.turrets.clear();
            const Helm* helm = w.reg.try_get<Helm>(e);
            o.can_fly = helm && w.reg.all_of<Handling>(e);
            const FireControl* fire = w.reg.try_get<FireControl>(e);
            o.has_guns = fire;
            if (fire) o.fire = *fire;
            const Hull* hull = w.reg.try_get<Hull>(e);
            o.hull_frac = hull && hull->structure_max > 0 ? hull->structure / hull->structure_max : 1;
            o.destroyed = hull && hull->destroyed;
            o.now = w.hull_state(e, *o.type);
            o.doors = std::ranges::any_of(o.now.open, [](float x) { return x > 0; });
            o.wreck = hull && hull->from.id;
            o.asked = berth && berth->asked;
            o.home = berth ? berth->home.id : 0;
            o.bay = berth ? berth->hangar.id : 0;
            o.place = berth ? berth->place : 0;
            o.called = berth && berth->called;
            o.own_order = berth && berth->own;
            o.missiles = o.launchers = o.hangars = 0;
            o.recalled = false;
            o.orders.clear();
            o.bays.clear();
            o.engines_frac = 1;
            o.duty = pilot ? pilot->duty : Duty::Hunt;
            o.fire_rule = pilot ? pilot->fire : FireRule::Free;
            if (o.wreck) for (u32 k = 0; k < o.type->turrets.size(); ++k) if (!o.now.gone.has(o.type->turrets[k].zone)) {  // the turrets on a piece went with it
                SceneTurret lost;
                lost.index = k;
                lost.health_frac = 0;
                lost.turn_deg = o.type->turrets[k].heading_deg;
                o.turrets.push_back(lost);
            }
            o.shield_frac = 0;
            o.shielded = false;
            if (const Shield* sh = w.reg.try_get<Shield>(e); sh && sh->strength > 0) {
                const float all[6] = {sh->fore, sh->aft, sh->port, sh->starboard, sh->dorsal, sh->ventral};
                o.shielded = true;
                o.shield_frac = 1;
                for (u32 i = 0; i < std::clamp(sh->facings, 1u, 6u); ++i) o.shield_frac = std::min(o.shield_frac, all[i] / std::max(1e-6f, sh->most(i)));
            }
            if (o.can_fly) { o.helm = *helm; o.handling = w.reg.get<Handling>(e); }
        } else if (const Turret* turret = w.reg.try_get<Turret>(e)) {
            const auto owner = where.find(w.reg.get<Parent>(e).owner.id);
            if (owner != where.end() && turret->index < s.ships[owner->second].type->turrets.size()) {
                SceneShip& o = s.ships[owner->second];
                const WeaponType* weapon = w.catalog->weapon(o.type->turret_kinds[o.type->turrets[turret->index].kind].weapon);
                o.turrets.push_back({turret->index, turret->health_frac, turret->turn_deg, turret->raise_deg, turret->turn_dps, turret->raise_dps, weapon ? 1 - std::clamp(turret->wait_s / weapon->interval_s, 0.f, 1.f) : 1, turret->aim_m, turret->state});
            }
        } else if (const Launcher* tube = w.reg.try_get<Launcher>(e)) {
            if (const auto owner = where.find(w.reg.get<Parent>(e).owner.id); owner != where.end() && tube->health_frac > 0) { s.ships[owner->second].missiles += tube->loaded; ++s.ships[owner->second].launchers; }
        } else if (const Hangar* bay = w.reg.try_get<Hangar>(e)) {
            if (const auto owner = where.find(w.reg.get<Parent>(e).owner.id); owner != where.end()) {
                SceneShip& o = s.ships[owner->second];
                const HangarType* kind = bay->index < o.type->hangars.size() ? &o.type->hangars[bay->index] : nullptr;
                o.bays.push_back({kind ? kind->id : "", bay->stored, bay->out, bay->wanted, bay->lost, bay->recall, kind && kind->doors_s > 0, bay->doors, bay->order, id, bay->index, bay->squads});
                if (kind) o.bays.back().wings.resize(squadrons_in(*kind));
                for (const Wing& g : w.wings) if (g.hangar.id == id && g.number < o.bays.back().wings.size()) o.bays.back().wings[g.number] = {g.task, g.target.id};
                if (bay->lost) continue;
                ++s.ships[owner->second].hangars; s.ships[owner->second].recalled |= bay->recall; }
        } else if (const Engine* engine = w.reg.try_get<Engine>(e)) {
            const auto owner = where.find(w.reg.get<Parent>(e).owner.id);
            const Gimbal* gimbal = w.reg.try_get<Gimbal>(e);
            if (owner == where.end()) continue;
            SceneShip& o = s.ships[owner->second];
            SceneEngine one{engine->pos_m, to_float(swung(*engine, gimbal)), engine->output_frac, engine->force_max_n, engine->thruster};
            if (!one.thruster) for (const EngineType& t : o.type->engines) if (!t.thruster && t.pos_m == engine->pos_m) { one.radius_m = t.radius_m; one.glow = t.glow; break; }
            o.engines.push_back(one);
            if (!one.thruster) { float& most = thrust[o.id]; const float had = most * o.engines_frac; most += engine->force_max_n; o.engines_frac = (had + engine->force_max_n * (engine->enabled ? engine->health_frac : 0)) / std::max(1.f, most); }
        }
    }
    s.ships.resize(n);
    for (const Order& one : w.orders) if (const auto of = where.find(one.ship.id); of != where.end()) s.ships[of->second].orders.push_back({one.id, one.target.id, one.kind, one.at, one.faces, one.face, one.radius_m});
    // What the eyes cannot see is not in the picture at all, so nothing that draws, sounds or points at ships has to think of it.
    s.contacts.clear();
    if (!s.eyes.empty()) {
        for (const Contact& c : w.contacts) {
            const auto of = where.find(c.ship.id);
            if (c.side != s.eyes || c.now >= Sight::Track || of == where.end()) continue;
            const SceneShip& o = s.ships[of->second];
            s.contacts.push_back({c.ship.id, c.now, c.best, c.best == Sight::Known ? o.path : "", c.best == Sight::Known ? o.type : nullptr, c.at, c.velocity_mps, c.error_m, c.age_s});
        }
        std::erase_if(s.ships, [&](const SceneShip& o) { return o.side != s.eyes && !o.wreck && w.sees(s.eyes, o.id) < Sight::Track; });
    }
    s.shots.clear();
    for (const Shot& one : w.shots) if (const WeaponType* t = w.catalog->weapon(one.weapon)) s.shots.push_back({one.pos_m, one.velocity_mps, t->colour, t->length_m, t->width_m, float(one.age * kTickSeconds)});
    size_t flying = 0;
    s.missiles.resize(w.missiles.size());
    for (const Missile& m : w.missiles) {
        const WeaponType* t = w.catalog->weapon(m.weapon);
        if (!t || !t->flight) continue;
        SceneMissile& o = s.missiles[flying++];
        o = {m.id, m.target.id, m.owner.id, t, m.side, m.pos_m, m.velocity_mps, m.nose, m.turn_radps, m.jets, m.push, float(m.age * kTickSeconds), m.target.id && m.lost_s <= 0};
    }
    s.missiles.resize(flying);
    leave_trails(s, before);
    s.scars.clear();
    const SceneShip* under = nullptr;
    for (const Scar& c : w.scars) {
        if (!under || under->id != c.ship.id) { const auto o = std::ranges::find(s.ships, c.ship.id, &SceneShip::id); under = o == s.ships.end() ? nullptr : &*o; }
        Vec3 at = c.at;  // a mark on a door moves with it
        if (u32 door = 0; under && !under->type->doors.empty() && under->type->door_in(c.zone, &door)) at = under->type->door_place(door, under->now)(at);
        if (!under) continue;
        s.scars.push_back({c.ship.id, c.zone, c.kind, at, c.normal, c.size_m, c.depth, c.heat, double(c.tick) * kTickSeconds});
    }
    s.net.clear();
    const Shield* shield = nullptr;
    u64 whose = 0;
    for (const NetCell& c : w.net) {
        if (c.ship.id != whose) { whose = c.ship.id; shield = w.get<Shield>(whose); }
        u32 torn = 0;
        if (c.solid) for (int i = 0; i < 6; ++i) if (const NetCell* next = w.patch(c.ship.id, c.side, c.q + kNetWays[i][0], c.r + kNetWays[i][1], c.layer); next && !next->solid) torn |= 1u << i;
        if (!s.eyes.empty() && !std::as_const(s).find(c.ship.id)) continue;
        s.net.push_back({c.ship.id, c.side, c.at, c.normal, c.whole, c.quiet_s, torn, (u32(c.q) * 7u + u32(c.r) * 13u + u32(c.layer) * 5u) & 31u, c.solid, u32(c.layer), shield && shield->layers > u32(c.layer) ? shield->layers - 1 - u32(c.layer) : 0});
    }
    if (ticked && !w.flashes.empty()) {
        std::scoped_lock lock(mutex_);
        for (const Flash& f : w.flashes) if (flashes_.size() < 20000) flashes_.push_back({f, double(w.tick) * kTickSeconds, flash_count_++});
    }
    buffer_.publish();

    std::vector<SceneEvent> fresh;
    for (auto e = access_.events().rbegin(); e != access_.events().rend() && e->id > seen_event_; ++e) {
        std::string text;
        if (e->type == "collision.impact") text = std::format("Hit at {:.0f} m/s", e->data.value("speed_mps", 0.0));
        else if (e->type == "engine.disabled") text = e->subject.substr(e->subject.rfind('/') + 1) + (e->data.value("cause", "") == "destroyed" ? " destroyed" : " off");
        else if (e->type == "engine.restored") text = e->subject.substr(e->subject.rfind('/') + 1) + " back";
        else if (e->type == "shield.down") text = "Shield down: " + e->data.value("facing", "");
        else if (e->type == "shield.torn") { text = "Shield torn: " + e->data.value("facing", ""); if (const int n = e->data.value("layers", 1); n > 1) text += std::format(", layer {} of {}", e->data.value("layer", 1), n); }
        else if (e->type == "target.lost") text = "Target lost";
        else if (e->type == "missile.launched") { const WeaponType* t = w.catalog->weapon(e->data.value("weapon", "")); text = (t ? t->name : "Missile") + (e->data.value("target", "").empty() ? " away, not locked" : " away"); }
        else if (e->type == "missile.shot_down") text = "Your missile was shot down";
        else if (e->type == "missile.spent") text = "Your missile missed";
        else if (e->type == "missile.hit" && e->data.is_object()) { text = "Hit by a missile"; const std::string by = e->data.value("by", ""); fresh.push_back({"missile.struck", by, std::string("Your missile hit ") + e->subject.substr(e->subject.rfind('/') + 1)}); }
        else if (e->type == "weapon.empty") text = "Guns are empty";
        else if (e->type == "hangar.caught") { fresh.push_back({e->type, e->data.value("craft", ""), "Tractor beam has you"}); }
        else if (e->type == "hangar.landed") { fresh.push_back({e->type, e->data.value("craft", ""), "Landed: repairs, fuel and weapons"}); }
        else if (e->type == "hangar.launched") { fresh.push_back({e->type, e->data.value("craft", ""), "Ready and launched"}); }
        else if (e->type == "hangar.lost") text = "Hangar lost";
        else if (e->type == "hangar.opening") text = e->data.value("hatch", false) ? "Hatch opening" : "Hangar doors opening";
        else if (e->type == "hangar.closed") text = "Hangar doors shut";
        else if (e->type == "tubes.opening") text = "Missile hatches opening";
        else if (e->type == "tubes.shut") text = "Missile hatches shut";
        else if (e->type == "turret.destroyed") {
            text = "Turret destroyed: " + e->data.value("turret", "");
            const u64 id = w.id_of(e->subject);
            if (const Ship* ship = id ? w.get<Ship>(id) : nullptr)
                if (const auto type = w.catalog->ships.find(ship->type); type != w.catalog->ships.end())
                    for (const auto& k : type->second.turret_kinds) if (k.id == e->data.value("kind", "")) text = k.name + " destroyed";
        }
        else if (e->type == "ship.destroyed") text = e->subject.substr(e->subject.rfind('/') + 1) + " destroyed";
        else if (e->type == "engine.fuel_empty") text = "Out of fuel";
        else if (e->type == "helm.saturated") text = "The engines cannot give what you ask";
        else if (e->type == "data.reloaded" && e->tick > 0) text = "Ship files reloaded";
        else if (e->type == "data.load_failed") text = "A ship file has a mistake: " + e->data.value("message", "");
        if (!text.empty() && e->type == "ship.destroyed" && !s.eyes.empty()) if (const u64 id = w.id_of(e->subject); where.contains(id) && !std::as_const(s).find(id)) continue;  // nobody saw it
        if (!text.empty()) fresh.push_back({e->type, e->subject, std::move(text)});
    }
    if (!access_.events().empty()) seen_event_ = access_.events().back().id;
    if (fresh.empty()) return;
    std::scoped_lock lock(mutex_);
    events_.insert(events_.end(), std::make_move_iterator(fresh.rbegin()), std::make_move_iterator(fresh.rend()));
}

std::vector<SceneEvent> SceneFeed::take_events() {
    std::scoped_lock lock(mutex_);
    return std::exchange(events_, {});
}

std::vector<SceneFlash> SceneFeed::take_flashes() {
    std::scoped_lock lock(mutex_);
    return std::exchange(flashes_, {});
}

void SceneFeed::Clock::advance(double real_dt, double now, double state_s, double made_s, double speed, bool paused) {
    const double goal = paused ? state_s : state_s + std::clamp((now - made_s) * speed, 0.0, 1.5 * kTickSeconds);
    if (!paused) at += real_dt * speed;
    const double off = goal - at;
    if (std::abs(off) > 4 * kTickSeconds) at = goal;                 // a jump: loading, or a long stop
    else at += off * (1 - std::exp(-real_dt * (paused ? 30 : 6)));   // otherwise pull gently, so uneven ticks do not show
}

void SceneFeed::begin_frame(double now) {
    buffer_.take();
    const Scene& s = buffer_.front();
    clock_.advance(std::clamp(now - last_frame_, 0.0, 0.25), now, double(s.tick) * kTickSeconds, s.made_s, s.speed, s.paused);
    last_frame_ = now;
}

Pose SceneFeed::pose(const SceneShip& s, bool ahead) const {
    const double past = clock_.at - double(scene().tick) * kTickSeconds;  // since the newest state
    if (scene().paused) return {s.pos1, s.rot1};
    if (ahead && !s.touched) return guess_ahead(s, std::clamp(past, 0.0, 1.5 * kTickSeconds));
    const double a = std::clamp(past / kTickSeconds, 0.0, 1.0);
    return {s.pos0 + (s.pos1 - s.pos0) * a, slerp(s.rot0, s.rot1, float(a))};
}

}  // namespace ssg
