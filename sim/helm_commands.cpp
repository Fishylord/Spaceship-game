// Flying: what a pilot may ask for, and tuning and testing of engines and handling.
#include "sim/command.h"
#include "sim/motion.h"

namespace ssg {
namespace {

struct Throttle { EntityRef ship; float value{}; };
struct Turn { EntityRef ship; std::optional<float> pitch, yaw, roll; };
struct Translate { EntityRef ship; std::optional<float> right, up, forward; };
struct Assist { EntityRef ship; std::optional<bool> rotation, translation, limiter; };
struct SpeedLimit { EntityRef ship; float speed_mps{}; };
struct Face { EntityRef ship; Vec3 direction{0, 0, -1}; float yaw = 0, pitch = 0; };
struct OnlyShip { EntityRef ship; };
struct EngineOn { EntityRef ship; std::string engine; bool on = true; };
struct EngineOverride { EntityRef ship; std::string engine; std::optional<float> throttle; };
struct GimbalLock { EntityRef ship; bool locked = true; };
struct Bank { EntityRef ship; BankMode mode{}; float strength = 1; };
struct Tune { EntityRef ship; std::string field; float value{}; };
struct SetHealth { EntityRef ship; std::string component; float health_frac{}; };

Helm& helm_of(Context& x, u64 ship) {
    Helm& h = *x.world.find_part<Helm>(ship);
    h.engaged = true;
    return h;
}

// The engines meant by a name: one id, or engines, thrusters or all.
std::vector<u64> engines_named(const World& w, u64 ship, const std::string& name) {
    std::vector<u64> out;
    for (const u64 id : w.children(ship)) {
        const Engine* e = w.get<Engine>(id);
        if (e && (name == "all" || name == (e->thruster ? "thrusters" : "engines") || name == w.get<Name>(id)->id)) out.push_back(id);
    }
    return out;
}
Result no_engine(const World& w, u64 ship, const std::string& name, const char* arg) {
    std::vector<std::string> names{"all", "engines", "thrusters"};
    for (const u64 id : w.children(ship)) if (w.get<Engine>(id)) names.push_back(w.get<Name>(id)->id);
    Result r = fail("unknown_target", std::format("{} has no engine called '{}'.", w.path_of(ship), name), arg);
    r.error->did_you_mean = closest(name, names);
    return r;
}

double tidy(double v) { return std::round(v * 1e4) / 1e4; }
// 52 kN, 43 GN; 10 t, 40 million t.
std::string force_text(double n) {
    const double a = std::abs(n);
    return a >= 9.995e8 ? std::format("{:.3g} GN", n / 1e9) : a >= 9.995e5 ? std::format("{:.3g} MN", n / 1e6) : std::format("{:.0f} kN", n / 1e3 + 0.0);
}
std::string mass_text(double kg) { return kg >= 1e9 ? std::format("{:.3g} million t", kg / 1e9) : kg >= 1e6 ? std::format("{:.3g} thousand t", kg / 1e6) : std::format("{:.2f} t", kg / 1e3); }
constexpr double kDeg = 180 / 3.14159265358979323846;

}  // namespace

void register_helm_commands(CommandRegistry& r) {
    using K = CommandKind;
    {
        auto c = r.add<Throttle>("helm.set_throttle", K::Intent, "Sets the forward speed as a share of the speed limit. With drift cancel off it sets thrust instead.");
        c.arg("ship", &Throttle::ship).need().has("Helm");
        c.arg("value", &Throttle::value).need().range(-1, 1).doc("-1 to 1");
        c.example({{"ship", "/ships/red_1"}, {"value", 0.8}}).see({"/ships/<id>/Helm", "/ships/<id>/motion"});
        c.apply([](Context& x, const Throttle& a) { helm_of(x, a.ship.id).throttle = a.value; return ok(); });
    }
    {
        auto c = r.add<Turn>("helm.set_turn", K::Intent, "Asks for a turn rate as a share of the ship's best. Pitch or yaw ends helm.face; roll alone does not.");
        c.arg("ship", &Turn::ship).need().has("Helm");
        c.arg("pitch", &Turn::pitch).range(-1, 1).doc("Nose up");
        c.arg("yaw", &Turn::yaw).range(-1, 1).doc("Nose right");
        c.arg("roll", &Turn::roll).range(-1, 1).doc("Right wing down");
        c.example({{"ship", "/ships/red_1"}, {"pitch", 1}, {"yaw", 0}}).see({"/ships/<id>/Helm"});
        c.apply([](Context& x, const Turn& a) {
            Helm& h = helm_of(x, a.ship.id);
            if (a.pitch || a.yaw) h.aiming = false;
            if (a.pitch) h.pitch = *a.pitch;
            if (a.yaw) h.yaw = *a.yaw;
            if (a.roll) h.roll = *a.roll;
            return ok();
        });
    }
    {
        auto c = r.add<Translate>("helm.set_translation", K::Intent, "Asks for sideways, vertical and extra forward movement.");
        c.arg("ship", &Translate::ship).need().has("Helm");
        c.arg("right", &Translate::right).range(-1, 1);
        c.arg("up", &Translate::up).range(-1, 1);
        c.arg("forward", &Translate::forward).range(-1, 1).doc("Added to the throttle");
        c.example({{"ship", "/ships/red_1"}, {"right", -1}});
        c.apply([](Context& x, const Translate& a) {
            Helm& h = helm_of(x, a.ship.id);
            if (a.right) h.right = *a.right;
            if (a.up) h.up = *a.up;
            if (a.forward) h.forward = *a.forward;
            return ok();
        });
    }
    {
        auto c = r.add<Face>("helm.face", K::Intent, "Turns the nose to a direction of the star system and holds it there.");
        c.arg("ship", &Face::ship).need().has("Helm");
        c.arg("direction", &Face::direction).need().doc("Any length; only the direction counts");
        c.arg("yaw", &Face::yaw).range(-1, 1).doc("Turns sideways at this share of the ship's best instead, while pitch still aims. For the turn keys");
        c.arg("pitch", &Face::pitch).range(-1, 1).doc("The same for nose up, while sideways still aims");
        c.example({{"ship", "/ships/red_1"}, {"direction", {{"right", 1}, {"up", 0.2}, {"fwd", 1}}}});
        c.check([](Context&, const Face& a) { const float n = length(a.direction); return n > 1e-6f && n < 1e6f ? ok() : fail("bad_argument", "'direction' needs a length above 0.", "direction"); });
        c.apply([](Context& x, const Face& a) {
            Helm& h = helm_of(x, a.ship.id);
            h.aiming = true;
            h.aim = normalized(a.direction);
            h.pitch = a.pitch;
            h.yaw = a.yaw;
            return ok();
        });
    }
    {
        auto c = r.add<Assist>("helm.set_assist", K::Intent, "Switches the flight computer's three helpers.");
        c.arg("ship", &Assist::ship).need().has("Helm");
        c.arg("rotation", &Assist::rotation).doc("Holds turn rates and balances engines");
        c.arg("translation", &Assist::translation).doc("Drift cancel: keeps the ship flying where it points");
        c.arg("limiter", &Assist::limiter).doc("Holds the speed limit");
        c.example({{"ship", "/ships/red_1"}, {"translation", false}});
        c.apply([](Context& x, const Assist& a) {
            Helm& h = helm_of(x, a.ship.id);
            if (a.rotation) h.assist_rotation = *a.rotation;
            if (a.translation) h.assist_translation = *a.translation;
            if (a.limiter) h.assist_limiter = *a.limiter;
            return ok({{"rotation", h.assist_rotation}, {"translation", h.assist_translation}, {"limiter", h.assist_limiter}});
        });
    }
    {
        auto c = r.add<SpeedLimit>("helm.set_speed_limit", K::Intent, "Lowers the top speed. 0 gives back the ship's own limit.");
        c.arg("ship", &SpeedLimit::ship).need().has("Helm");
        c.arg("speed_mps", &SpeedLimit::speed_mps).need().range(0, 1e6);
        c.example({{"ship", "/ships/red_1"}, {"speed_mps", 150}});
        c.apply([](Context& x, const SpeedLimit& a) { helm_of(x, a.ship.id).speed_limit_mps = a.speed_mps; return ok(); });
    }
    {
        auto c = r.add<OnlyShip>("helm.stop", K::Intent, "Lets go of the stick and brakes to rest.");
        c.arg("ship", &OnlyShip::ship).need().has("Helm");
        c.example({{"ship", "/ships/red_1"}});
        c.apply([](Context& x, const OnlyShip& a) { const bool lock = helm_of(x, a.ship.id).gimbal_lock; Helm h; h.engaged = true; h.gimbal_lock = lock; *x.world.find_part<Helm>(a.ship.id) = h; return ok(); });
    }
    {
        auto c = r.add<EngineOn>("helm.set_engine_enabled", K::Intent, "Shuts engines down or starts them.");
        c.arg("ship", &EngineOn::ship).need().has("Helm");
        c.arg("engine", &EngineOn::engine).need().doc("An engine id, or engines, thrusters or all");
        c.arg("on", &EngineOn::on);
        c.example({{"ship", "/ships/red_1"}, {"engine", "engines"}, {"on", false}}).raises({"engine.disabled", "engine.restored"}).see({"/ships/<id>/engines/<id>"});
        c.check([](Context& x, const EngineOn& a) { return x.world.id_of(x.world.path_of(a.ship.id)) && !engines_named(x.world, a.ship.id, a.engine).empty() ? ok() : no_engine(x.world, a.ship.id, a.engine, "engine"); });
        c.apply([](Context& x, const EngineOn& a) {
            Json changed = Json::array();
            for (const u64 id : engines_named(x.world, a.ship.id, a.engine)) {
                Engine& e = *x.world.find_part<Engine>(id);
                if (e.enabled == a.on) continue;
                e.enabled = a.on;
                x.world.emit(a.on ? "engine.restored" : "engine.disabled", id, {{"cause", "switched"}});
                changed.push_back(x.world.path_of(id));
            }
            return ok({{"changed", changed}});
        });
    }
    {
        auto c = r.add<EngineOverride>("helm.set_engine_override", K::Intent, "Holds engines at a fixed setting; the flight computer works around them.");
        c.arg("ship", &EngineOverride::ship).need().has("Helm");
        c.arg("engine", &EngineOverride::engine).need().doc("An engine id, or engines, thrusters or all");
        c.arg("throttle", &EngineOverride::throttle).range(0, 1).doc("Leave out to give them back to the flight computer");
        c.example({{"ship", "/ships/red_1"}, {"engine", "engines"}, {"throttle", 0.5}});
        c.check([](Context& x, const EngineOverride& a) { return engines_named(x.world, a.ship.id, a.engine).empty() ? no_engine(x.world, a.ship.id, a.engine, "engine") : ok(); });
        c.apply([](Context& x, const EngineOverride& a) {
            for (const u64 id : engines_named(x.world, a.ship.id, a.engine)) x.world.find_part<Engine>(id)->override_frac = a.throttle.value_or(-1);
            return ok();
        });
    }
    {
        auto c = r.add<GimbalLock>("helm.set_gimbal_lock", K::Intent, "Holds the main engines straight, or lets them swing again.");
        c.arg("ship", &GimbalLock::ship).need().has("Helm");
        c.arg("locked", &GimbalLock::locked);
        c.example({{"ship", "/ships/red_1"}, {"locked", true}});
        c.apply([](Context& x, const GimbalLock& a) { x.world.find_part<Helm>(a.ship.id)->gimbal_lock = a.locked; return ok(); });
    }
    {
        auto c = r.add<Bank>("helm.set_bank_mode", K::Intent, "Chooses whether the ship rolls into turns.");
        c.arg("ship", &Bank::ship).need().has("Handling");
        c.arg("mode", &Bank::mode).need().one_of({"flat", "aircraft", "level"}).doc("level is not built yet and acts as flat");
        c.arg("strength", &Bank::strength).range(0, 1);
        c.example({{"ship", "/ships/red_1"}, {"mode", "flat"}});
        c.apply([](Context& x, const Bank& a) { auto& h = *x.world.find_part<Handling>(a.ship.id); h.bank = a.mode; h.bank_strength = a.strength; return ok(); });
    }
    {
        auto c = r.add<Tune>("helm.set_profile_value", K::Edit, "Changes one handling value of one ship, while it flies. Editing the ship file changes every ship of its type.");
        c.arg("ship", &Tune::ship).need().has("Handling");
        c.arg("field", &Tune::field).need().doc("A field of Handling, such as pitch_dps");
        c.arg("value", &Tune::value).need();
        c.example({{"ship", "/ships/red_1"}, {"field", "time_to_turn_s"}, {"value", 0.3}}).see({"/types/Handling", "/ships/<id>/Handling"});
        c.apply([](Context& x, const Tune& a) {
            const TypeDef& t = component_of<Handling>().type;
            const FieldDef* f = t.find(a.field);
            if (!f || f->type != FieldType::F32) {
                std::vector<std::string> names;
                for (const auto& d : t.fields) if (d.type == FieldType::F32) names.push_back(d.name);
                Result e = fail("unknown_target", std::format("Handling has no number called '{}'.", a.field), "field");
                e.error->did_you_mean = closest(a.field, names);
                e.error->detail = {{"fields", names}};
                return e;
            }
            if (auto e = read_field(*f, a.value, &x.tx->edit<Handling>(a.ship.id), nullptr, JsonMode::People)) { e->arg = "value"; return Result{std::move(e), {}}; }
            return ok();
        });
    }
    {
        auto c = r.add<SetHealth>("damage.set_component", K::Edit, "Sets the health of an engine, thruster, gun or turret. 0 destroys it. For tests and scenarios.");
        c.arg("ship", &SetHealth::ship).need().has("Ship");
        c.arg("component", &SetHealth::component).need().doc("The id of a part, or engines, thrusters, guns, turrets or all");
        c.arg("health_frac", &SetHealth::health_frac).need().range(0, 1);
        c.example({{"ship", "/ships/red_1"}, {"component", "engines"}, {"health_frac", 0}}).raises({"engine.disabled", "engine.restored", "turret.destroyed", "turret.restored"});
        static const auto named = [](const World& w, const SetHealth& a) {
            std::vector<u64> out = engines_named(w, a.ship.id, a.component);
            for (const u64 id : w.children(a.ship.id)) {
                const char* group = w.get<Gun>(id) ? "guns" : w.get<Turret>(id) ? "turrets" : nullptr;
                if (group && (a.component == "all" || a.component == group || a.component == w.get<Name>(id)->id)) out.push_back(id);
            }
            return out;
        };
        c.check([](Context& x, const SetHealth& a) {
            if (!named(x.world, a).empty()) return ok();
            std::vector<std::string> names{"all", "engines", "thrusters", "guns", "turrets"};
            for (const u64 id : x.world.children(a.ship.id)) if (x.world.get<Engine>(id) || x.world.get<Gun>(id) || x.world.get<Turret>(id)) names.push_back(x.world.get<Name>(id)->id);
            Result e = fail("unknown_target", std::format("{} has no part called '{}'.", x.world.path_of(a.ship.id), a.component), "component");
            e.error->did_you_mean = closest(a.component, names);
            return e;
        });
        c.apply([](Context& x, const SetHealth& a) {
            for (const u64 id : named(x.world, a)) {
                if (x.world.get<Gun>(id)) { x.tx->edit<Gun>(id).health_frac = a.health_frac; continue; }
                if (x.world.get<Turret>(id)) {
                    Turret& t = x.tx->edit<Turret>(id);
                    const bool stood = t.health_frac > 0;
                    t.health_frac = a.health_frac;
                    if (stood != (a.health_frac > 0)) x.world.emit(stood ? "turret.destroyed" : "turret.restored", a.ship.id, {{"turret", x.world.get<Name>(id)->id}, {"kind", t.kind}});
                    continue;
                }
                Engine& e = x.tx->edit<Engine>(id);
                if ((e.health_frac > 0) != (a.health_frac > 0)) x.world.emit(a.health_frac > 0 ? "engine.restored" : "engine.disabled", id, {{"cause", a.health_frac > 0 ? "repaired" : "destroyed"}});
                e.health_frac = a.health_frac;
            }
            return ok();
        });
    }
}

const std::vector<std::string>& ship_view_names() {
    static const std::vector<std::string> names{"motion", "panel", "weapons", "damage", "turning", "helm/authority", "helm/envelope", "handling/derived"};
    return names;
}

std::optional<Json> ship_view(const World& w, u64 id, std::string_view name) {
    const Transform* t = w.get<Transform>(id);
    const RigidBody* b = w.get<RigidBody>(id);
    if (!t || !b) return std::nullopt;
    auto axes = [](DVec3 v, const char* unit) { return Json{{std::string("right") + unit, tidy(v.x)}, {std::string("up") + unit, tidy(v.y)}, {std::string("fwd") + unit, tidy(-v.z)}}; };
    if (name == "motion") {
        const DQuat to_ship = conjugate(normalized(to_double(t->rot)));
        const DVec3 own = rotate(to_ship, b->velocity_mps);
        const Vec3 r = b->turn_rate_radps;
        Json j = {{"at", axes(t->pos_m, "_m")}, {"speed_mps", tidy(length(b->velocity_mps))}, {"velocity", axes(b->velocity_mps, "_mps")}, {"own_velocity", axes(own, "_mps")},
                  {"pitch_dps", tidy(r.x * kDeg)}, {"yaw_dps", tidy(-r.y * kDeg)}, {"roll_dps", tidy(-r.z * kDeg)}, {"turn_rate_dps", tidy(length(r) * kDeg)}};
        j["face"] = field_json(*component_of<Transform>().type.find("rot"), t, nullptr, JsonMode::People);
        return j;
    }
    // How hard the ship can turn now and where that comes from.
    auto turning = [&]() -> std::optional<Json> {
        const Mass* weight = w.get<Mass>(id);
        const Handling* feel = w.get<Handling>(id);
        const Torquers* gyros = w.get<Torquers>(id);
        const Helm* helm = w.get<Helm>(id);
        if (!weight || !feel || !gyros || !helm) return std::nullopt;
        EngineList list;
        for (const u64 p : w.children(id)) if (const Engine* e = w.get<Engine>(p)) list.emplace_back(e, w.get<Gimbal>(p));
        const Fuel* fuel = w.get<Fuel>(id);
        const TurnPower p = turn_power(list, *weight, *feel, *gyros, fuel && fuel->mass_kg <= 0, helm->gimbal_lock);
        Json j = Json::object();
        for (const auto& [axis, at] : {std::pair{"pitch", &DVec3::x}, std::pair{"yaw", &DVec3::y}, std::pair{"roll", &DVec3::z}})
            j[axis] = {{"rate_dps", tidy(p.rate_max.*at * kDeg)}, {"most_dps2", tidy(p.most.*at * kDeg)}, {"from_thrust_dps2", tidy(p.thrust.*at * kDeg)}, {"from_swing_dps2", tidy(p.swing.*at * kDeg)},
                       {"from_thrusters_dps2", tidy(p.thrusters.*at * kDeg)}, {"from_gyros_dps2", tidy(p.gyros.*at * kDeg)}};
        return j;
    };
    if (name == "turning") return turning();
    if (name == "weapons") {
        const FireControl* f = w.get<FireControl>(id);
        if (!f) return std::nullopt;
        const double off = std::sqrt(std::max(0.f, (f->area_rr - f->area_uu) * (f->area_rr - f->area_uu) / 4 + f->area_ru * f->area_ru)), middle = (f->area_rr + f->area_uu) / 2;
        Json j = {{"firing", f->firing}, {"adjust", f->adjust}, {"target", f->target.id ? w.path_of(f->target.id) : ""}, {"solved", f->solved}, {"in_reach", f->in_reach}, {"distance_m", tidy(length(f->lead))}, {"flight_s", tidy(f->flight_s)}, {"chance_pct", tidy(100 * f->chance)},
                  {"area_long_m", tidy(std::sqrt(middle + off))}, {"area_short_m", tidy(std::sqrt(std::max(0.0, middle - off)))}, {"target_accel_mps2", tidy(length(f->seen_accel))}, {"shots", f->shots}, {"hits", f->hits}};
        j["guns"] = Json::array();
        for (const u64 p : w.children(id)) if (const Gun* g = w.get<Gun>(p)) {
            const WeaponType* t = w.catalog->weapon(g->weapon);
            j["guns"].push_back({{"id", w.get<Name>(p)->id}, {"weapon", g->weapon}, {"name", t ? t->name : ""}, {"health_pct", tidy(100 * g->health_frac)}});
        }
        if (f->rounds_max) { j["rounds"] = f->rounds; j["rounds_max"] = f->rounds_max; }
        j["seeker_s"] = tidy(f->seeker_s);
        j["launchers"] = Json::array();
        for (const u64 p : w.children(id)) if (const Launcher* l = w.get<Launcher>(p))
            j["launchers"].push_back({{"id", w.get<Name>(p)->id}, {"weapon", l->weapon}, {"loaded", l->loaded}, {"most", l->most}, {"wait_s", tidy(l->wait_s)}, {"next_in_s", l->loaded < l->most && l->restock_s > 0 ? Json(tidy(l->restock_s - l->restocked_s)) : Json()}, {"health_pct", tidy(100 * l->health_frac)}});
        return j;
    }
    auto turret_groups = [&] {  // per kind: how many still stand
        const Ship* s = w.get<Ship>(id);
        const auto type = s ? w.catalog->ships.find(s->type) : w.catalog->ships.end();
        Json out = Json::array();
        if (type == w.catalog->ships.end()) return out;
        for (const TurretKind& k : type->second.turret_kinds) {
            int all = 0, stand = 0;
            for (const u64 p : w.children(id)) if (const Turret* u = w.get<Turret>(p); u && u->kind == k.id) { ++all; stand += u->health_frac > 0; }
            if (all) out.push_back({{"kind", k.id}, {"name", k.name}, {"count", all}, {"working", stand}, {"pct", tidy(100.0 * stand / all)}});
        }
        return out;
    };
    if (name == "damage") {
        const Hull* h = w.get<Hull>(id);
        if (!h) return std::nullopt;
        Json j = {{"hull_pct", tidy(100 * h->structure / std::max(1.f, h->structure_max))}, {"destroyed", h->destroyed}, {"zones", Json::object()}};
        if (const Shield* s = w.get<Shield>(id)) {
            const std::array<std::pair<const char*, float>, 6> all{{{"fore", s->fore}, {"aft", s->aft}, {"port", s->port}, {"starboard", s->starboard}, {"dorsal", s->dorsal}, {"ventral", s->ventral}}};
            for (u32 i = 0; i < std::min(6u, s->facings); ++i) j["shield_pct"][all[i].first] = tidy(100 * all[i].second / std::max(1e-6f, s->most(i)));
            j["shield_heat_pct"] = tidy(100 * s->heat);
            std::vector<std::array<u32, 2>> layers(std::max(1u, s->layers));  // from the outermost: worn patches and holes
            for (const NetCell& c : w.net) if (c.ship.id == id && c.layer < i32(layers.size())) ++layers[size_t(c.layer)][!c.solid];
            for (const auto& [worn, open] : layers) j["shield_layers"].push_back({{"worn", worn}, {"holes", open}});
        }
        for (const u64 p : w.children(id)) if (const Zone* z = w.get<Zone>(p)) j["zones"][w.get<Name>(p)->id] = {{"structure_pct", tidy(100 * z->structure / z->structure_max)}, {"armour_mm", tidy(z->armour_mm)}, {"temperature_k", tidy(z->temperature_k)}};
        for (const u64 p : w.children(id)) if (const Module* m = w.get<Module>(p)) j["modules"][w.get<Name>(p)->id] = {{"health_pct", tidy(100 * m->health_frac)}, {"explodes_in_s", tidy(std::max(0.f, m->fuse_s))}};
        j["power_pct"] = tidy(100 * h->power);
        j["blind"] = h->blind;
        j["turrets"] = turret_groups();
        for (const u64 p : w.children(id)) if (const Turret* u = w.get<Turret>(p); u && u->health_frac < 1) j["damaged_turrets"][w.get<Name>(p)->id] = tidy(100 * u->health_frac);
        return j;
    }
    if (name == "panel") {  // what the player's screens show
        const Ship* s = w.get<Ship>(id);
        const Mass* weight = w.get<Mass>(id);
        const auto type = s ? w.catalog->ships.find(s->type) : w.catalog->ships.end();
        Json j = {{"id", w.get<Name>(id)->id}, {"name", type == w.catalog->ships.end() ? (s ? s->type : "") : type->second.name}, {"mass_kg", weight ? weight->mass_kg : 0}, {"mass", mass_text(weight ? weight->mass_kg : 0)}, {"speed_mps", tidy(length(b->velocity_mps))}};
        if (const Fuel* f = w.get<Fuel>(id); f && f->capacity_kg > 0) j["fuel_pct"] = tidy(100 * f->mass_kg / f->capacity_kg);
        j["turrets"] = turret_groups();
        const Helm* helm = w.get<Helm>(id);
        const Handling* feel = w.get<Handling>(id);
        const FlightComputer* c = w.get<FlightComputer>(id);
        if (!helm || !feel || !c) return j;
        j["limit_mps"] = helm->speed_limit_mps > 0 ? std::min(helm->speed_limit_mps, feel->speed_limit_mps) : feel->speed_limit_mps;
        j["throttle_pct"] = tidy(100 * std::abs(helm->throttle));
        j["backwards"] = helm->throttle < 0;
        j["throttle"] = helm->assist_translation ? std::format("Set to {:.0f} m/s", helm->throttle * j["limit_mps"].get<double>() + 0.0) : std::format("Push {:.0f}%", 100 * helm->throttle + 0.0);
        const double speed = length(b->velocity_mps), ahead_mps = -rotate(conjugate(to_double(w.get<Transform>(id)->rot)), b->velocity_mps).z;
        j["shown_mps"] = std::round(ahead_mps < -0.5 * speed ? -speed : speed) + 0.0;  // below zero: flying backwards
        j["weapon"] = "";
        j["adjust"] = false;
        j["guns"] = Json::array();
        j["target"] = "";
        j["locked"] = false;
        j["self_choose"] = "";
        j["rounds"] = ""; j["rounds_pct"] = 0; j["rounds_low"] = false;
        j["tubes"] = ""; j["tubes_state"] = ""; j["tubes_ready"] = false; j["lock_pct"] = 0;
        j["bay"] = ""; j["berth"] = ""; j["incoming"] = "";
        j["side"] = w.get<Ship>(id)->side;
        if (const FireControl* f = w.get<FireControl>(id)) {
            j["adjust"] = f->adjust;
            for (const u64 p : w.children(id)) if (const Gun* g = w.get<Gun>(p)) { if (const WeaponType* fitted = w.catalog->weapon(g->weapon)) j["weapon"] = fitted->name; break; }
            if (type != w.catalog->ships.end() && type->second.guns.empty() && type->second.armed()) {  // per weapon: how many turrets follow, are on the mark and are loaded
                const WeaponType* one = f->chosen.empty() ? nullptr : w.catalog->weapon(f->chosen);
                j["weapon"] = one ? one->name : "All turrets";
                j["self_choose"] = f->self_choose == SelfChoose::All ? "All turrets pick their own targets" : f->self_choose == SelfChoose::Idle ? "Turrets you are not using pick their own targets" : "Turrets only follow you";
                struct Row { int all = 0, ready = 0, on = 0; double load = 0, found = 0; };
                std::map<std::string, Row> rows;
                for (const u64 p : w.children(id)) if (const Turret* u = w.get<Turret>(p); u && u->health_frac > 0 && u->index < type->second.turrets.size())
                    if (const WeaponType* g = w.catalog->weapon(type->second.turret_kinds[type->second.turrets[u->index].kind].weapon)) {
                        Row& r = rows[g->id];
                        ++r.all; r.ready += u->wait_s <= 0; r.on += u->state == TurretState::OnTarget; r.load += 1 - std::clamp(u->wait_s / g->interval_s, 0.f, 1.f); r.found += u->ranged;
                    }
                j["guns"] = Json::array();
                for (const auto& k : type->second.turret_kinds) if (const auto r = rows.find(k.weapon); r != rows.end() && r->second.all) {
                    j["guns"].push_back({{"name", w.catalog->weapon(k.weapon)->name}, {"all", r->second.all}, {"on", r->second.on}, {"ready", r->second.ready}, {"load_pct", tidy(100 * r->second.load / r->second.all)}, {"range_found_pct", tidy(100 * r->second.found / r->second.all)}, {"chosen", f->chosen.empty() || f->chosen == k.weapon}});
                    r->second.all = 0;
                }
            }
            j["target"] = f->target.id ? w.path_of(f->target.id).substr(w.path_of(f->target.id).rfind('/') + 1) : "";
            j["locked"] = f->locked;
            if (f->rounds_max) {
                j["rounds"] = f->rounds ? std::format("Gas for {} shots", f->rounds) : std::string("Guns are empty");
                j["rounds_pct"] = tidy(100.0 * f->rounds / f->rounds_max);
                j["rounds_low"] = f->rounds * 5 < f->rounds_max;
            }
            u32 loaded = 0, most = 0;
            float next = 1e9f, wait = 1e9f;
            bool opening = false;
            for (const u64 p : w.children(id)) if (const TubeHatch* h = w.get<TubeHatch>(p)) opening |= f->launch && h->open < 0.95f && h->idle_s <= 0;
            const WeaponType* kind = nullptr;
            for (const u64 p : w.children(id)) if (const Launcher* l = w.get<Launcher>(p); l && l->health_frac > 0) {
                loaded += l->loaded; most += l->most;
                if (const WeaponType* t = w.catalog->weapon(l->weapon)) kind = t;
                if (l->loaded) wait = std::min(wait, l->wait_s);
                if (l->loaded < l->most && l->restock_s > 0) next = std::min(next, l->restock_s - l->restocked_s);
            }
            if (most && kind && kind->flight) {
                const float need = kind->flight->lock_s, have = std::min(1.f, f->seeker_s / std::max(0.01f, need));
                const std::string more = next < 1e8f ? std::format("next in {:.0f} s", next) : "";
                j["tubes"] = std::format("{}: {} of {}", kind->name, loaded, most);
                j["lock_pct"] = loaded ? tidy(100 * have) : 0;
                j["tubes_ready"] = loaded && have >= 1 && wait <= 0;
                j["tubes_state"] = opening ? std::string("Hatches opening") : !loaded ? (more.empty() ? "Empty: land to load new ones (L)" : "Empty, " + more) : !f->target.id ? "No target" + (more.empty() ? "" : ", " + more) : have >= 1 ? "Locked: launch (F)" : have > 0 ? "Locking" : "Keep the target in front";
            }
        }
        for (const u64 p : w.children(id)) if (const Hangar* h = w.get<Hangar>(p)) {
            const auto craft = type != w.catalog->ships.end() && h->index < type->second.hangars.size() ? w.catalog->ships.find(type->second.hangars[h->index].craft) : w.catalog->ships.end();
            j["bay"] = h->lost ? std::string("Hangar lost") : std::format("{}: {} inside, {} out{} (H)", craft == w.catalog->ships.end() ? "Hangar" : craft->second.name, h->stored, h->out, h->recall ? ", coming home" : "");
        }
        if (const Berth* b = w.get<Berth>(id)) j["berth"] = b->phase == BerthPhase::Coming ? "Tractor beam has you" : b->phase == BerthPhase::Inside ? std::format("In the hangar: ready in {:.0f} s", std::max(0.f, b->timer_s)) : b->phase == BerthPhase::Leaving ? "Leaving the hangar" : b->asked ? "Landing: fly to the hangar of a carrier" : "";
        {
            int coming = 0;
            double soon = 1e9;
            for (const Missile& m : w.missiles) if (m.target.id == id) {
                ++coming;
                const DVec3 d = w.get<Transform>(id)->pos_m - m.pos_m;
                if (const double close = dot(m.velocity_mps - b->velocity_mps, normalized(d)); close > 1) soon = std::min(soon, length(d) / close);
            }
            if (coming) j["incoming"] = coming == 1 ? (soon < 1e8 ? std::format("Missile, {:.0f} s", soon) : "Missile behind you") : soon < 1e8 ? std::format("{} missiles, first in {:.0f} s", coming, soon) : std::format("{} missiles", coming);
        }
        if (const Hull* h = w.get<Hull>(id)) j["hull_pct"] = tidy(100 * h->structure / std::max(1.f, h->structure_max));
        if (const Shield* shield = w.get<Shield>(id); shield && shield->strength > 0) {
            const float all[6] = {shield->fore, shield->aft, shield->port, shield->starboard, shield->dorsal, shield->ventral};
            float least = 1;
            for (u32 i = 0; i < std::clamp(shield->facings, 1u, 6u); ++i) least = std::min(least, all[i] / std::max(1e-6f, shield->most(i)));
            j["shield_pct"] = tidy(100 * least);
        }
        j["turn_dps"] = tidy(length(b->turn_rate_radps) * kDeg);
        j["balance"] = helm->assist_rotation;
        j["drift_cancel"] = helm->assist_translation;
        j["short"] = c->short_ticks >= 15;
        DVec3 push;
        int alive = 0;
        j["engines"] = Json::array();
        j["thrusters"] = Json::array();
        for (const u64 part : w.children(id)) {
            const Engine* e = w.get<Engine>(part);
            if (!e) continue;
            push = push + swung(*e, w.get<Gimbal>(part)) * (double(e->force_max_n) * e->output_frac);
            if (!e->thruster) alive += e->health_frac > 0 && e->enabled;
            j[e->thruster ? "thrusters" : "engines"].push_back({{"id", w.get<Name>(part)->id}, {"health_pct", tidy(100 * e->health_frac)}, {"output_pct", tidy(100 * e->output_frac)}, {"bar_pct", tidy(100 * std::abs(e->output_frac))},
                                                                    {"reverse", e->output_frac < -0.005f}, {"force_kn", tidy(e->force_max_n * e->output_frac / 1000)}, {"force", force_text(double(e->force_max_n) * e->output_frac)}});
            if (const Gimbal* g = w.get<Gimbal>(part)) {
                const double r = g->right_deg, u = g->up_deg;
                j["engines"].back()["swing_deg"] = tidy(std::hypot(r, u));
                j["engines"].back()["swing"] = std::hypot(r, u) < 0.5 ? "" : std::abs(r) >= std::abs(u) ? (r > 0 ? "right" : "left") : (u > 0 ? "up" : "down");
            }
        }
        if (auto t = turning()) {
            j["turning"] = Json::object();
            for (const char* axis : {"yaw", "pitch"}) {
                const Json& a = (*t)[axis];
                const double push = a["from_thrust_dps2"], swing = a["from_swing_dps2"], rest = a["from_thrusters_dps2"].get<double>() + a["from_gyros_dps2"].get<double>(), all = std::max(1e-9, push + swing + rest);
                j["turning"][axis] = {{"rate", std::format("{:.{}f}°/s", a["rate_dps"].get<double>(), a["rate_dps"].get<double>() < 10 ? 1 : 0)}, {"push_pct", std::round(100 * push / all)}, {"swing_pct", std::round(100 * swing / all)}, {"rest_pct", std::round(100 * rest / all)}};
            }
        }
        j["alive"] = alive;
        double ahead = 0, back = 0;  // from the engines that still work, over the mass now
        const Fuel* tank = w.get<Fuel>(id);
        for (const u64 part : w.children(id))
            if (const Engine* e = w.get<Engine>(part); e && !e->thruster && e->enabled && !(tank && tank->mass_kg <= 0)) {
                ahead -= double(e->force_max_n) * e->health_frac * e->axis.z;
                back -= double(e->force_max_n) * e->health_frac * e->reverse_frac * e->axis.z;
            }
        if (weight && ahead > 0 && back > 0) {
            const double a = ahead / weight->mass_kg, b2 = back / weight->mass_kg, limit = j["limit_mps"];
            j["push"] = {{"ahead", std::format("{:.{}f} m/s²", a, a < 10 ? 1 : 0)}, {"back", std::format("{:.{}f} m/s²", b2, b2 < 10 ? 1 : 0)}, {"to_limit_s", std::round(limit / a)}, {"stop_s", std::round(limit / b2)}};
        }
        j["engine_count"] = j["engines"].size();
        j["accel_mps2"] = weight ? tidy(length(push) / weight->mass_kg) : 0;
        return j;
    }
    const Mass* m = w.get<Mass>(id);
    const Handling* h = w.get<Handling>(id);
    const FlightComputer* fc = w.get<FlightComputer>(id);
    if (!m || !h || !fc) return std::nullopt;
    if (name == "helm/authority") {
        const SymMat3 I = m->inertia();
        auto turning = [&](Vec3 nm) { return Json{{"pitch_dps2", tidy(nm.x / I.xx * kDeg)}, {"yaw_dps2", tidy(-nm.y / I.yy * kDeg)}, {"roll_dps2", tidy(-nm.z / I.zz * kDeg)}}; };
        return Json{{"wanted_accel", axes(to_double(fc->wanted_force_n) * (1 / m->mass_kg), "_mps2")}, {"given_accel", axes(to_double(fc->got_force_n) * (1 / m->mass_kg), "_mps2")},
                    {"wanted_turn", turning(fc->wanted_torque_nm)}, {"given_turn", turning(fc->got_torque_nm)}, {"short_of_force", fc->short_of_force}, {"short_of_torque", fc->short_of_torque}};
    }
    if (name == "helm/envelope") {  // the most the engines can push along each axis now, ignoring the turning it causes
        double most[6]{};
        const Fuel* fuel = w.get<Fuel>(id);
        for (const u64 part : w.children(id)) {
            const Engine* e = w.get<Engine>(part);
            if (!e || !e->enabled || (fuel && fuel->mass_kg <= 0)) continue;
            const double f = double(e->force_max_n) * e->health_frac / m->mass_kg;
            most[0] += std::max(0.f, e->axis.x) * f; most[1] += std::max(0.f, -e->axis.x) * f;
            most[2] += std::max(0.f, e->axis.y) * f; most[3] += std::max(0.f, -e->axis.y) * f;
            most[4] += std::max(0.f, -e->axis.z) * f; most[5] += std::max(0.f, e->axis.z) * f;
        }
        return Json{{"right_mps2", tidy(most[0])}, {"left_mps2", tidy(most[1])}, {"up_mps2", tidy(most[2])}, {"down_mps2", tidy(most[3])}, {"fwd_mps2", tidy(most[4])}, {"rev_mps2", tidy(most[5])}};
    }
    if (name == "handling/derived") {
        const auto now = turning();
        const double best = now ? std::max((*now)["pitch"]["rate_dps"].get<double>(), (*now)["yaw"]["rate_dps"].get<double>()) : h->pitch_dps;
        const double limit = h->speed_limit_mps, flip = 180 / std::max(1e-3, best) + h->time_to_turn_s + 0.5 * h->turn_build_s;
        return Json{{"turn_gain", turn_gain(*h)}, {"to_limit_s", tidy(limit / h->fwd_mps2)}, {"turn_180_s", tidy(flip)}, {"stop_s", tidy(limit / h->rev_mps2)},
                    {"stop_m", tidy(limit * limit / (2 * h->rev_mps2) + limit * h->spool_s)}, {"flip_and_burn_m", tidy(limit * flip + limit * limit / (2 * h->fwd_mps2))},
                    {"corner_speed_mps", tidy(h->up_mps2 / (h->pitch_dps / kDeg))}};
    }
    return std::nullopt;
}

}  // namespace ssg
