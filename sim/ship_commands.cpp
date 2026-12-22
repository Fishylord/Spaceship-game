#include "sim/command.h"

namespace ssg {

const char* name_of(CommandKind k) { return k == CommandKind::Intent ? "intent" : k == CommandKind::Edit ? "edit" : "session"; }
const char* name_of(Caller c) {
    constexpr const char* names[] = {"player", "agent", "script", "ai", "test"};
    return names[size_t(c)];
}

Json CommandDef::json() const {
    Json j = {{"name", name}, {"help", help}, {"kind", name_of(kind)}, {"args", type_schema(args)}};
    j["examples"] = Json::array();
    for (const auto& e : examples) j["examples"].push_back({{"cmd", name}, {"args", e}});
    if (!events.empty()) j["events"] = events;
    if (!queries.empty()) j["queries"] = queries;
    return j;
}

namespace {

struct Spawn {
    std::string type, id, side = "neutral";
    DVec3 at;
    Quat face;
    DVec3 velocity;
};
struct Target { EntityRef ship; };
struct SetKinematics {
    EntityRef ship;
    std::optional<DVec3> at;
    std::optional<Quat> face;
    std::optional<DVec3> velocity;
    std::optional<float> pitch_dps, yaw_dps, roll_dps;
};

bool valid_id(const std::string& id) {
    return !id.empty() && id.size() <= 40 && std::ranges::all_of(id, [](char c) { return (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_'; });
}

}  // namespace

void register_ship_commands(CommandRegistry& r) {
    {
        auto c = r.add<Spawn>("ship.spawn", CommandKind::Edit, "Creates a ship from its ship file.");
        c.arg("type", &Spawn::type).need().doc("Folder name in data/ships, such as x_wing_t65b");
        c.arg("id", &Spawn::id).need().doc("New name: lowercase letters, digits and underscores");
        c.arg("side", &Spawn::side).doc("Side in the battle");
        c.arg("at", &Spawn::at).in("m").doc("Position in the star system");
        c.arg("face", &Spawn::face).doc("Direction the nose points");
        c.arg("velocity", &Spawn::velocity).in("mps").doc("Starting velocity");
        c.example({{"type", "x_wing_t65b"}, {"id", "red_1"}, {"side", "rebel"}, {"at", {{"right_m", 0}, {"up_m", 50}, {"fwd_m", 200}}}, {"face", {{"yaw_deg", 90}}}});
        c.raises({"ship.spawned"}).see({"/ships/<id>", "/data/ships"});
        c.check([](Context& x, const Spawn& a) {
            const auto& ships = x.world.catalog->ships;
            if (!ships.contains(a.type)) {
                std::vector<std::string> names;
                for (const auto& [id, t] : ships) names.push_back(id);
                Result e = fail("unknown_target", std::format("There is no ship type '{}'.", a.type), "type");
                e.error->did_you_mean = closest(a.type, names);
                e.error->detail = {{"types", names}};
                return e;
            }
            if (!valid_id(a.id)) return fail("bad_argument", "'id' may only have lowercase letters, digits and underscores, and at most 40 of them.", "id");
            if (x.world.id_of("/ships/" + a.id)) return fail("precondition_failed", std::format("/ships/{} already exists.", a.id), "id");
            return ok();
        });
        c.apply([](Context& x, const Spawn& a) {
            const u64 id = x.tx->create("ships", a.id);
            x.tx->edit<Transform>(id) = {a.at, a.face};
            x.tx->edit<RigidBody>(id) = {a.velocity, {}};
            x.tx->edit<Ship>(id) = {a.type, a.side};
            x.world.emit("ship.spawned", id, {{"type", a.type}, {"side", a.side}});
            return ok({{"path", x.world.path_of(id)}});
        });
    }
    {
        auto c = r.add<Target>("ship.despawn", CommandKind::Edit, "Removes a ship.");
        c.arg("ship", &Target::ship).need().has("Ship");
        c.example({{"ship", "/ships/red_1"}}).raises({"ship.despawned"});
        c.apply([](Context& x, const Target& a) {
            x.world.emit("ship.despawned", a.ship.id);
            x.tx->destroy(a.ship.id);
            return ok();
        });
    }
    {
        auto c = r.add<SetKinematics>("ship.set_kinematics", CommandKind::Edit, "Places a ship and sets its motion. For tests and scenarios. Parts left out stay as they are.");
        c.arg("ship", &SetKinematics::ship).need().has("Ship");
        c.arg("at", &SetKinematics::at).in("m").doc("Position in the star system");
        c.arg("face", &SetKinematics::face).doc("Direction the nose points");
        c.arg("velocity", &SetKinematics::velocity).in("mps").doc("Velocity");
        c.arg("pitch_dps", &SetKinematics::pitch_dps).range(-2000, 2000).doc("Turn rate, nose up");
        c.arg("yaw_dps", &SetKinematics::yaw_dps).range(-2000, 2000).doc("Turn rate, nose right");
        c.arg("roll_dps", &SetKinematics::roll_dps).range(-2000, 2000).doc("Turn rate, right wing down");
        c.example({{"ship", "/ships/red_1"}, {"velocity", {{"fwd_mps", 100}}}, {"yaw_dps", 30}});
        c.apply([](Context& x, const SetKinematics& a) {
            auto& t = x.tx->edit<Transform>(a.ship.id);
            auto& b = x.tx->edit<RigidBody>(a.ship.id);
            if (a.at) t.pos_m = *a.at;
            if (a.face) t.rot = *a.face;
            if (a.velocity) b.velocity_mps = *a.velocity;
            if (a.pitch_dps) b.turn_rate_radps.x = *a.pitch_dps * kRadPerDeg;
            if (a.yaw_dps) b.turn_rate_radps.y = -*a.yaw_dps * kRadPerDeg;
            if (a.roll_dps) b.turn_rate_radps.z = -*a.roll_dps * kRadPerDeg;
            return ok();
        });
    }
}

}  // namespace ssg
