#include "sim/components.h"

namespace ssg {
namespace {

template <class T> const ComponentDef* g_def = nullptr;

template <class T>
TypeDef& add(std::deque<ComponentDef>& all, std::string name, std::string help) {
    ComponentDef& c = all.emplace_back();
    c.type = describe<T>(std::move(name), std::move(help));
    c.get = [](const entt::registry& r, entt::entity e) -> const void* { return r.try_get<T>(e); };
    c.make = [](entt::registry& r, entt::entity e) -> void* { return &r.get_or_emplace<T>(e); };
    c.remove = [](entt::registry& r, entt::entity e) { r.remove<T>(e); };
    c.prepare = [](entt::registry& r) { r.storage<T>(); };
    g_def<T> = &c;
    return c.type;
}

std::deque<ComponentDef> build() {
    std::deque<ComponentDef> all;
    {
        auto& t = add<Name>(all, "Name", "Where the object sits in the path tree.");
        t.field("group", &Name::group).doc("The list it belongs to, such as ships");
        t.field("id", &Name::id).doc("Its own name, which never changes");
        t.check_complete<Name>();
    }
    {
        auto& t = add<Parent>(all, "Parent", "The object this one belongs to.");
        t.field("owner", &Parent::owner);
        t.check_complete<Parent>();
    }
    {
        auto& t = add<Transform>(all, "Transform", "Position and direction in the star system.");
        t.field("pos_m", &Transform::pos_m).in("m").doc("Position");
        t.field("rot", &Transform::rot).doc("Direction the nose points, and roll");
        t.check_complete<Transform>();
    }
    {
        auto& t = add<RigidBody>(all, "RigidBody", "Motion of a solid object.");
        t.field("velocity_mps", &RigidBody::velocity_mps).in("mps").doc("Velocity");
        t.field("turn_rate_radps", &RigidBody::turn_rate_radps).in("radps").doc("Turn rate about the object's own axes");
        t.check_complete<RigidBody>();
    }
    {
        auto& t = add<Ship>(all, "Ship", "A ship and who it belongs to.");
        t.field("type", &Ship::type).doc("Folder name in data/ships");
        t.field("side", &Ship::side).doc("Side in the battle");
        t.check_complete<Ship>();
    }
    {
        auto& t = add<Mass>(all, "Mass", "Weight and how it is spread. Computed from hull zones, engines and fuel.");
        t.field("mass_kg", &Mass::mass_kg).is_derived();
        t.field("com_m", &Mass::com_m).in("m").is_derived().doc("Centre of mass in the ship's own frame");
        t.field("i_pitch_kgm2", &Mass::i_pitch_kgm2).is_derived();
        t.field("i_yaw_kgm2", &Mass::i_yaw_kgm2).is_derived();
        t.field("i_roll_kgm2", &Mass::i_roll_kgm2).is_derived();
        t.field("i_pitch_yaw_kgm2", &Mass::i_pitch_yaw_kgm2).is_derived();
        t.field("i_pitch_roll_kgm2", &Mass::i_pitch_roll_kgm2).is_derived();
        t.field("i_yaw_roll_kgm2", &Mass::i_yaw_roll_kgm2).is_derived();
        t.check_complete<Mass>();
    }
    {
        auto& t = add<Fuel>(all, "Fuel", "Propellant for engines and thrusters.");
        t.field("mass_kg", &Fuel::mass_kg);
        t.field("capacity_kg", &Fuel::capacity_kg);
        t.field("full_burn_kgps", &Fuel::full_burn_kgps).doc("Use with every main engine at full");
        t.field("weighed_kg", &Fuel::weighed_kg).is_derived().doc("Fuel when the ship was last weighed");
        t.check_complete<Fuel>();
    }
    {
        auto& t = add<Engine>(all, "Engine", "A main engine or thruster nozzle. It pushes the ship at its own position.");
        t.field("pos_m", &Engine::pos_m).in("m").doc("Position in the ship's frame");
        t.field("axis", &Engine::axis).doc("Direction of the push on the ship");
        t.field("force_max_n", &Engine::force_max_n);
        t.field("health_frac", &Engine::health_frac).range(0, 1);
        t.field("command_frac", &Engine::command_frac).range(-1, 1).doc("What the flight computer asks for; below 0 is reverse");
        t.field("output_frac", &Engine::output_frac).range(-1, 1).doc("What it gives now; below 0 it pulls backwards");
        t.field("override_frac", &Engine::override_frac).doc("A fixed setting; below 0 the flight computer decides");
        t.field("reverse_frac", &Engine::reverse_frac).range(0, 1).doc("Share of its push it can give in reverse");
        t.field("thruster", &Engine::thruster).doc("A small nozzle, not a main engine");
        t.field("enabled", &Engine::enabled);
        t.check_complete<Engine>();
    }
    {
        auto& t = add<Gimbal>(all, "Gimbal", "Swings a main engine's push sideways.");
        t.field("max_deg", &Gimbal::max_deg);
        t.field("slew_dps", &Gimbal::slew_dps);
        t.field("right_deg", &Gimbal::right_deg);
        t.field("up_deg", &Gimbal::up_deg);
        t.check_complete<Gimbal>();
    }
    {
        auto& t = add<Torquers>(all, "Torquers", "Gyros that turn the ship without fuel. Weak, but they work with every thruster dead.");
        t.field("pitch_nm", &Torquers::pitch_nm);
        t.field("yaw_nm", &Torquers::yaw_nm);
        t.field("roll_nm", &Torquers::roll_nm);
        t.field("output_nm", &Torquers::output_nm).in("nm");
        t.check_complete<Torquers>();
    }
    {
        auto& t = add<Handling>(all, "Handling", "How the ship feels. helm.set_profile_value changes one ship; the ship file changes all of its type.");
        t.field("speed_limit_mps", &Handling::speed_limit_mps).range(1, 1e6);
        t.field("pitch_dps", &Handling::pitch_dps).range(0.01, 720).doc("Highest rate allowed. What is reached depends on where the engines sit; see /ships/<id>/turning");
        t.field("yaw_dps", &Handling::yaw_dps).range(0.01, 720);
        t.field("roll_dps", &Handling::roll_dps).range(0.01, 720);
        t.field("time_to_turn_s", &Handling::time_to_turn_s).range(0.05, 120);
        t.field("spool_s", &Handling::spool_s).range(0.01, 60).doc("Time for main engines to reach 63% of a new setting; thrusters take a quarter");
        t.field("velocity_gain", &Handling::velocity_gain).range(0.01, 20).doc("How hard the assist chases the wanted speed");
        t.field("fwd_mps2", &Handling::fwd_mps2).range(0, 1e5);
        t.field("rev_mps2", &Handling::rev_mps2).range(0, 1e5);
        t.field("side_mps2", &Handling::side_mps2).range(0, 1e5);
        t.field("up_mps2", &Handling::up_mps2).range(0, 1e5);
        t.field("down_mps2", &Handling::down_mps2).range(0, 1e5);
        t.field("bank", &Handling::bank).one_of({"flat", "aircraft", "level"});
        t.field("bank_strength", &Handling::bank_strength).range(0, 1);
        t.field("turn_build_s", &Handling::turn_build_s).range(0, 120).doc("How long a turn is held before it reaches its full rate. Higher feels heavier and makes small corrections easier");
        t.field("thruster_turn_share", &Handling::thruster_turn_share).range(0, 1).doc("What the small thrusters add to a turn, as a share of the highest rates");
        t.check_complete<Handling>();
    }
    {
        auto& t = add<Helm>(all, "Helm", "What the pilot wants, whoever the pilot is.");
        t.field("engaged", &Helm::engaged).doc("false: nobody flies, and the ship coasts");
        t.field("throttle", &Helm::throttle).range(-1, 1).doc("Share of the speed limit, or of full thrust with drift cancel off");
        t.field("pitch", &Helm::pitch).range(-1, 1).doc("Nose up");
        t.field("yaw", &Helm::yaw).range(-1, 1).doc("Nose right");
        t.field("roll", &Helm::roll).range(-1, 1).doc("Right wing down");
        t.field("right", &Helm::right).range(-1, 1);
        t.field("up", &Helm::up).range(-1, 1);
        t.field("forward", &Helm::forward).range(-1, 1);
        t.field("aiming", &Helm::aiming).doc("Turn the nose to 'aim'");
        t.field("aim", &Helm::aim).doc("Direction in the star system");
        t.field("assist_rotation", &Helm::assist_rotation);
        t.field("assist_translation", &Helm::assist_translation).doc("Drift cancel");
        t.field("assist_limiter", &Helm::assist_limiter);
        t.field("gimbal_lock", &Helm::gimbal_lock).doc("Holds main engines straight");
        t.field("speed_limit_mps", &Helm::speed_limit_mps).range(0, 1e6).doc("0 uses the ship's own limit");
        t.check_complete<Helm>();
    }
    {
        auto& t = add<FlightComputer>(all, "FlightComputer", "What was asked of the engines and what they could give, about the ship's own axes.");
        t.field("wanted_force_n", &FlightComputer::wanted_force_n).in("n");
        t.field("got_force_n", &FlightComputer::got_force_n).in("n");
        t.field("wanted_torque_nm", &FlightComputer::wanted_torque_nm).in("nm");
        t.field("got_torque_nm", &FlightComputer::got_torque_nm).in("nm");
        t.field("build", &FlightComputer::build).doc("How far each turn has built up: pitch, yaw, roll");
        t.field("at_low", &FlightComputer::at_low).is_derived();
        t.field("at_high", &FlightComputer::at_high).is_derived();
        t.field("short_of_force", &FlightComputer::short_of_force).doc("The engines cannot push as hard as asked");
        t.field("short_of_torque", &FlightComputer::short_of_torque).doc("The engines cannot turn the ship as hard as asked");
        t.field("short_ticks", &FlightComputer::short_ticks).is_derived();
        t.check_complete<FlightComputer>();
    }
    return all;
}

}  // namespace

const std::deque<ComponentDef>& components() {
    static const std::deque<ComponentDef> all = build();
    return all;
}

const ComponentDef* find_component(std::string_view name) {
    for (const auto& c : components())
        if (std::ranges::equal(c.type.name, name, [](char a, char b) { return std::tolower(a) == std::tolower(b); })) return &c;
    return nullptr;
}

template <class T> const ComponentDef& component_of() { components(); return *g_def<T>; }
template const ComponentDef& component_of<Name>();
template const ComponentDef& component_of<Parent>();
template const ComponentDef& component_of<Transform>();
template const ComponentDef& component_of<RigidBody>();
template const ComponentDef& component_of<Ship>();
template const ComponentDef& component_of<Mass>();
template const ComponentDef& component_of<Fuel>();
template const ComponentDef& component_of<Engine>();
template const ComponentDef& component_of<Gimbal>();
template const ComponentDef& component_of<Torquers>();
template const ComponentDef& component_of<Handling>();
template const ComponentDef& component_of<Helm>();
template const ComponentDef& component_of<FlightComputer>();

}  // namespace ssg
