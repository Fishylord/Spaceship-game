// One tick of movement: what each body would do alone, then collisions, then the result is written back.
#pragma once
#include "sim/catalog.h"

#include <entt/entt.hpp>

namespace ssg {

class World;
struct Event;

struct Rig {  // a moving object with its engines, found once and kept until the set of objects changes
    u64 id{};
    entt::entity e{};
    std::vector<entt::entity> engines, zones, guns, turrets, modules, launchers, hangars, hatches;  // by id
};

struct Move {  // where one body goes this tick, in 64-bit
    u64 id{};
    entt::entity e{};
    double mass_kg = 1;
    SymMat3 inertia{1, 1, 1, 0, 0, 0};
    DVec3 com_m;            // centre of mass in the body's own frame
    DVec3 at0, at1;         // centre of mass before and after
    DVec3 velocity;         // of the centre of mass, after
    DQuat rot0, rot1;
    DVec3 spin_mid;         // turn rate used for this tick, in system axes
    DVec3 spin;             // turn rate after, in system axes
    float radius_m{};       // ball around the origin; 0: does not collide
    DVec3 origin0;
    bool touched{};         // Jolt changed it
};

// Adds up what pushes a ship, about its centre of mass and in its own axes.
struct ForceSink {
    DVec3 com, force, twist, accel;
    void force_at(DVec3 n, DVec3 point_m) { force = force + n; twist = twist + cross(point_m - com, n); }
    void torque(DVec3 nm) { twist = twist + nm; }
    void acceleration(DVec3 a_mps2) { accel = accel + a_mps2; }  // gravity: the same on every part, and not felt
};

// Flight computer, engines, fuel and integration for one ship. Only touches that ship, so ships run side by side.
void move_alone(World& world, const Rig& rig, Move& move, std::vector<Event>& events);

std::pair<DVec3, DVec3> sideways(DVec3 axis);  // right and up as seen along an engine's push: where its nozzle can swing

// Where an engine pushes now, with its nozzle swung.
DVec3 swung(const Engine& engine, const Gimbal* gimbal);

// How hard a ship can turn, from where its engines sit. Per axis (pitch, yaw, roll) in rad/s2.
struct TurnPower {
    DVec3 thrust;     // one side pushing while the other pulls: wide engines yaw, tall ones pitch
    DVec3 swing;      // nozzles swung to one side: needs running engines, and distance behind the centre of mass
    DVec3 thrusters, gyros;
    DVec3 most;       // all of it together
    DVec3 rate_max;   // rad/s: what that reaches in the ship's time to turn, up to its highest allowed rate
};
using EngineList = std::vector<std::pair<const Engine*, const Gimbal*>>;
TurnPower turn_power(const EngineList& engines, const Mass& mass, const Handling& handling, const Torquers& torquers, bool out_of_fuel, bool nozzles_locked);

// Implicit midpoint: keeps energy and angular momentum over long spins, and lets lopsided bodies tumble as they should.
struct Spin { DVec3 mid, after; };
Spin spin_step(const SymMat3& inertia, DVec3 rate, DVec3 torque, double dt);

struct Impact { u64 a{}, b{}; DVec3 point; double speed_mps{}, energy_j{}; };

// Finds and resolves collisions with Jolt. Bodies are handed over only while something is near, relative to the heaviest of
// their group, and nothing is remembered between ticks. So there is no state to save, and distance from the star does not matter.
class Contacts {
public:
    Contacts();
    ~Contacts();
    std::vector<Impact> resolve(std::vector<Move>& moves, const World& world);
    u32 groups = 0, bodies = 0;  // handed over last tick

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
    std::vector<u32> order_;
};

}  // namespace ssg
