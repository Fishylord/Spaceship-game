// What an object in the world can have. Every field here is described in components.cpp.
#pragma once
#include "base/reflect.h"

#include <entt/entt.hpp>

namespace ssg {

struct Name { std::string group, id; };  // the last two steps of a path: ships, red_1
struct Parent { EntityRef owner; };
struct Transform { DVec3 pos_m; Quat rot; };
struct RigidBody { DVec3 velocity_mps; Vec3 turn_rate_radps; };  // turn rate about the ship's own right, up and back axes
struct Ship { std::string type, side; };

struct Mass {  // recomputed when fuel or parts change; inertia is about the centre of mass
    double mass_kg{};
    Vec3 com_m;
    double i_pitch_kgm2{}, i_yaw_kgm2{}, i_roll_kgm2{}, i_pitch_yaw_kgm2{}, i_pitch_roll_kgm2{}, i_yaw_roll_kgm2{};
    SymMat3 inertia() const { return {i_pitch_kgm2, i_yaw_kgm2, i_roll_kgm2, i_pitch_yaw_kgm2, i_pitch_roll_kgm2, i_yaw_roll_kgm2}; }
    void set_inertia(const SymMat3& m) { i_pitch_kgm2 = m.xx; i_yaw_kgm2 = m.yy; i_roll_kgm2 = m.zz; i_pitch_yaw_kgm2 = m.xy; i_pitch_roll_kgm2 = m.xz; i_yaw_roll_kgm2 = m.yz; }
};
struct Fuel { double mass_kg{}, capacity_kg{}, full_burn_kgps{}, weighed_kg{}; };  // weighed: what Mass was last computed with

struct Engine {  // a main engine or a thruster nozzle: anything that pushes along one line
    Vec3 pos_m, axis;
    float force_max_n{}, health_frac = 1, command_frac{}, output_frac{};
    float override_frac = -1;  // below 0: the flight computer decides
    float reverse_frac{};      // how much of its push it can give backwards; 0 for thrusters
    bool thruster{}, enabled = true;
};
struct Gimbal { float max_deg{}, slew_dps{}, right_deg{}, up_deg{}; };  // where a main engine's push is swung to
struct Torquers { float pitch_nm{}, yaw_nm{}, roll_nm{}; Vec3 output_nm; };

enum class BankMode : u8 { Flat, Aircraft, Level };
struct Handling {  // how the ship feels; from its ship file, and may be tuned per ship
    float speed_limit_mps{}, pitch_dps{}, yaw_dps{}, roll_dps{}, time_to_turn_s{}, spool_s{}, velocity_gain{};
    float fwd_mps2{}, rev_mps2{}, side_mps2{}, up_mps2{}, down_mps2{};
    BankMode bank{};
    float bank_strength{};
    float turn_build_s{};         // how long a turn is held before it reaches its full rate
    float thruster_turn_share{};  // of the turn rates above, what the small thrusters add; the rest must come from the engines
};
struct Helm {  // what whoever flies the ship wants. Nobody at the helm: engines idle and the ship coasts
    bool engaged{};
    float throttle{}, pitch{}, yaw{}, roll{}, right{}, up{}, forward{};
    bool aiming{};
    Vec3 aim{0, 0, -1};  // point the nose at this direction of the star system
    bool assist_rotation = true, assist_translation = true, assist_limiter = true, gimbal_lock = false;
    float speed_limit_mps{};  // 0: the ship's own limit
};
struct FlightComputer {
    Vec3 wanted_force_n, got_force_n, wanted_torque_nm, got_torque_nm;
    u64 at_low{}, at_high{};       // the solver starts from its last answer
    Vec3 build;                    // how far each turn has built up, -1 to 1: pitch, yaw, roll
    bool short_of_force{}, short_of_torque{};
    u32 short_ticks{};
};

struct ComponentDef {
    TypeDef type;
    const void* (*get)(const entt::registry&, entt::entity){};  // null if the entity has none
    void* (*make)(entt::registry&, entt::entity){};             // adds it, or returns the existing one
    void (*remove)(entt::registry&, entt::entity){};
    void (*prepare)(entt::registry&){};
};

const std::deque<ComponentDef>& components();  // in a fixed order, which hashing and snapshots rely on
const ComponentDef* find_component(std::string_view name);  // ignores case
template <class T> const ComponentDef& component_of();

}  // namespace ssg
