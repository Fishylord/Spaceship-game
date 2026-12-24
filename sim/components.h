// What an object in the world can have. Every field here is described in components.cpp.
#pragma once
#include "base/reflect.h"
#include "sim/shape.h"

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
struct Hull {
    float structure{}, structure_max{};
    bool destroyed{};
    u64 gone{}, gone_more{};  // a bit for every zone that is not part of this body any more, by its place in the ship's layout: the first 64, and those after them
    ZoneSet lost() const { return {gone, gone_more}; }
    void lose(ZoneSet z) { gone = z.low; gone_more = z.high; }
    EntityRef from;        // a wreck: the ship it broke off
    u32 pieces{};          // that have broken off so far
    float power = 1;       // what the reactors still give
    bool blind{};          // the bridge is lost: no fire adjustment
    bool loose{};          // something has come off: it is taken apart at the end of the tick
    bool mend{};           // takes away every mark at the next tick
    float ajar{};          // a wreck: how far the hangar doors of the ship were open when it broke off
};
inline constexpr u32 kMostLayers = 8;
struct Shield {  // energy per facing; ships with two facings use fore and aft, with one only fore
    u32 facings{};
    u32 layers = 1;   // nets one over the other, each with patches of its own. They draw on the same energy
    float strength{}, recharge_per_s{}, delay_s{}, per_m2 = 2.5f;
    float fore{}, aft{}, port{}, starboard{}, dorsal{}, ventral{};
    float fore_quiet_s{}, aft_quiet_s{}, port_quiet_s{}, starboard_quiet_s{}, dorsal_quiet_s{}, ventral_quiet_s{};  // since the last hit on that side
    float fore_power = 1, aft_power = 1, port_power = 1, starboard_power = 1, dorsal_power = 1, ventral_power = 1;  // times strength, per_m2 and recharge, on that side
    static constexpr float Shield::*kEnergy[6]{&Shield::fore, &Shield::aft, &Shield::port, &Shield::starboard, &Shield::dorsal, &Shield::ventral};
    static constexpr float Shield::*kQuiet[6]{&Shield::fore_quiet_s, &Shield::aft_quiet_s, &Shield::port_quiet_s, &Shield::starboard_quiet_s, &Shield::dorsal_quiet_s, &Shield::ventral_quiet_s};
    static constexpr float Shield::*kPower[6]{&Shield::fore_power, &Shield::aft_power, &Shield::port_power, &Shield::starboard_power, &Shield::dorsal_power, &Shield::ventral_power};
    float most(u32 side) const { return strength * this->*kPower[side]; }
    float heat{};     // 0 to 1, from plasma: a hot shield recharges slower
    bool mend{};      // makes the whole net new at the next tick
};
struct Zone {  // one 3D block of the hull with the armour in front of it
    Vec3 low, high;
    float structure{}, structure_max{}, armour_mm{}, armour_max_mm{};
    float temperature_k = 300;
    float hold = 1;            // how firmly a gutted zone still hangs on its neighbours; at 0 it comes off
};
enum class ModuleKind : u8 { ShieldProjector, Reactor, Magazine, Bridge };
struct Module {  // a machine inside a zone that the ship needs
    ModuleKind kind{};
    u32 index{};               // in ShipType::modules
    Vec3 pos_m;
    float hp_max{}, health_frac = 1;
    float fuse_s = -1;         // destroyed and about to blow up; below 0: not
};
struct Scar {  // a mark that a hit leaves on the hull
    EntityRef ship;
    u32 zone{}, kind{};        // kind: a DamageType, or Scar::kBreach where a zone burst open
    Vec3 at, normal;           // in the ship's frame
    float size_m{}, depth{}, heat{};  // depth: 0 on the surface, 1 right through
    u64 tick{};                // of the last hit there
    static constexpr u32 kBreach = 5;
};
const TypeDef& scar_type();
struct Gun {
    Vec3 pos_m;
    std::string weapon;  // a name in data/weapons.json
    float hp_max{}, health_frac = 1;
    float wait_s{};
};
struct Launcher {  // a tube for missiles or torpedoes
    Vec3 pos_m, axis{0, 0, -1};
    std::string weapon;        // one with a "flight" in data/weapons.json
    float hp_max{}, health_frac = 1;
    u32 loaded{}, most{};      // how many it has and can hold
    float wait_s{};            // until it can send off the next
    float restock_s{};         // how long one more takes to come up from the ship's magazine; 0: only a hangar brings new ones
    float restocked_s{};       // of that, done
    i32 hatch = -1;            // the hatch in front of it, in ShipType::tube_hatches
};
struct TubeHatch {  // doors in front of a group of tubes: they open to fire and shut again. See docs/02-simulation/weapons/guided-weapons.md
    u32 index{};               // in ShipType::tube_hatches
    float open{};              // 0 to 1
    float idle_s = 1e3f;       // since a missile last left or was to leave
    bool held{};               // told to stay open
};
enum class DoorOrder : u8 { Auto, Open, Shut };  // Auto: they open when a craft wants through
struct Hangar {  // where small ships start and land. See docs/02-simulation/ship-systems/hangars.md
    u32 index{};               // in ShipType::hangars
    u32 stored{}, out{};       // craft that are ready inside, and those that belong here and fly
    u32 wanted{};              // how many are still to be sent out
    bool recall{};             // its craft come home and stay
    bool lost{};               // shot to pieces, with everything in it
    float wait_s{};            // until the next can leave
    u32 made{};                // sent out so far, for their names
    float doors{}, hatch{};    // how far they are open, 0 to 1. A hatch is the small way out, for a few craft
    float idle_s{};            // since they were last needed
    DoorOrder order{};
    u32 squads{};              // the next craft are for these squadrons, a bit for each; 0: for any
};
enum class BerthPhase : u8 { Out, Coming, Inside, Leaving };
struct Berth {  // of a small ship: which hangar it belongs to, and whether it is in one
    EntityRef home, hangar;    // the ship that carries it, and the hangar it uses now
    BerthPhase phase{};
    float timer_s{};
    Vec3 from;                 // where the tractor beam took it, in the frame of its carrier
    bool asked{};              // wants to land: the next hangar in reach takes it in
    u32 place{};               // its own place in its squadrons, and in the queue in front of the opening
    bool called{};             // home, to stay there
    bool own{};                // it was told something of its own, and does not follow its squadron
};
enum class TurretState : u8 { Rest, Turning, OnTarget, HullInTheWay, TooFar, NoTarget };
struct Turret {  // a gun house that turns on the hull and can be shot off
    std::string kind;       // a kind in the ship's layout.json
    u32 index{};            // in ShipType::turrets
    Vec3 pos_m, up;
    float heading_deg{};    // where it points at rest
    float hp_max{}, health_frac = 1;
    float turn_deg{}, raise_deg{};    // where it points: from straight ahead to the right, and up from its deck
    float turn_dps{}, raise_dps{};
    float wait_s{};         // until it is loaded
    TurretState state{};
    EntityRef target;       // its own choice, when the ship lets turrets choose
    u64 missile{};          // or a missile in flight, by its number
    float aim_m{};          // how far away the spot is that it aims at; 0 at rest
    i32 section = -1;       // of a great target: the block its battery fires at, and the spot on it, in the target's frame
    Vec3 spot;
    float ranged{};         // 0 to 1: how well it has found the range by firing. Its spread narrows with that
    EntityRef ranged_on;
};
Quat turret_rotation(Vec3 up, float turn_deg);                // of the house, in the ship's frame
struct TurretAxes { Vec3 ahead, side, up; };                  // turn 0, turn 90 and straight up, in the ship's frame
TurretAxes turret_axes(Vec3 up);

enum class SelfChoose : u8 { Off, Idle, All };  // Idle: only turrets the pilot has no use for. All: every turret, while the pilot just steers
struct FireControl {
    bool firing{};
    bool adjust = true;        // the computer leads the target; off: the guns fire straight ahead
    float convergence_m = 500; // where the barrels cross when firing straight ahead
    EntityRef target;
    bool locked{};             // the pilot chose this target: it is kept wherever the ship points
    bool looking{};            // turrets follow `look`; otherwise they rest
    Vec3 look;                 // the spot the pilot points at, from the ship, in system axes, metres
    EntityRef look_on;         // the ship whose hull is under the reticle; `look` then stays on the same place of it
    Vec3 look_spot;            // that place, in its axes
    SelfChoose self_choose{};  // which turrets pick their own targets and fire
    std::string chosen;        // the weapon whose turrets follow the pilot; empty: all
    u32 next_gun{};
    float gap_s{}, track_s{};
    DVec3 seen_velocity;       // of the target, last tick
    Vec3 seen_accel;           // of the target, smoothed
    // The answer: where the target should be when a shot gets there, and how widely it could have moved by then.
    bool solved{}, in_reach{};
    Vec3 lead;                 // from the ship, in system axes, metres
    float flight_s{}, chance{};
    float area_rr{}, area_ru{}, area_uu{};  // spread across the line of fire, m2, along the ship's right and up
    u32 shots{}, hits{};
    float ranged{};            // of the turrets that follow the pilot, on average
    u32 rounds{}, rounds_max{};  // for the fixed guns: gas or shells left. rounds_max 0: as good as endless
    u32 launch{};              // missiles still to be sent off
    float seeker_s{};          // how long the missiles have had the target in view
    float salvo_s{};           // until the next tube may follow
};
// A guided missile or torpedo in flight. In one flat list, in the order they were sent off. See docs/02-simulation/weapons/guided-weapons.md
struct Missile {
    u64 id{};
    EntityRef owner;
    std::string side;
    u32 weapon{};              // WeaponType::code
    EntityRef target;          // none: it flies straight on
    i32 zone = -1;             // of a great target: the block of the hull it goes for, and where on it, in the target's frame
    Vec3 spot;
    u32 age{};
    DVec3 pos_m, velocity_mps;
    Vec3 nose{0, 0, -1};       // where it points, in system axes: not always where it flies
    Vec3 turn_radps;
    float fuel_s{};            // seconds of full thrust left. Side jets drink from the same tank
    float hp{};
    float lost_s{};            // since it last saw its target
    Vec3 round;                // the way round its own ship, while that lies between it and the target; zero: the way is free
    float push{};              // of its motor now, 0 to 1
    Vec3 jets;                 // of its side jets now, 0 to 1, in system axes
};
const TypeDef& missile_type();
struct Shot {  // a bolt or shell in flight. Not an entity: thousands live in one flat list
    u64 id{};
    EntityRef owner;
    u32 weapon{};  // WeaponType::code
    u32 age{}, life{};
    DVec3 pos_m, velocity_mps;
};
const TypeDef& shot_type();
// One worn or broken patch of a ship's shield. The net is a honeycomb laid over the hull from six sides; patches that are whole are not stored.
struct NetCell {
    EntityRef ship;
    i32 side{}, q{}, r{};  // which patch: see net_frame and net_index
    i32 layer{};           // 0: the outermost
    Vec3 at, normal;       // on the hull, in the ship's frame
    float whole = 1;       // 1: as new, 0: gone
    bool solid = true;     // stops shots. A broken patch is a hole until it has grown back far enough
    float quiet_s{};       // since the last hit on it
};
const TypeDef& net_cell_type();
class NetTable {  // finds patches in the list, which is in the order they were first worn
public:
    const NetCell* find(const std::vector<NetCell>& net, u64 ship, i32 side, i32 q, i32 r, i32 layer) const;
    void add(const std::vector<NetCell>& net, u32 index);
    void rebuild(const std::vector<NetCell>& net);
    size_t count() const { return count_; }

private:
    std::vector<u32> slots_;  // index + 1; 0: free
    size_t count_ = 0;
};
struct NetFrame { Vec3 out, u, v; };  // u x v = out
const NetFrame& net_frame(i32 side);  // as Shield::kEnergy: fore, aft, port, starboard, dorsal, ventral
inline constexpr i32 kNetWays[6][2]{{1, 0}, {0, 1}, {-1, 1}, {-1, 0}, {0, -1}, {1, -1}};  // neighbours, 60 degrees apart, from u towards v
std::pair<i32, i32> net_index(i32 side, Vec3 at, float cell_m);
Vec3 net_middle(i32 side, i32 q, i32 r, float cell_m);  // in the plane through the ship's origin

// Who sits in a ship that the player does not fly. See docs/04-control/ai/battle-pilots.md.
enum class Stance : u8 { None, Neutral, Hostile, Passive };  // None: nobody. Neutral: fights only those who hit it. Passive: runs, and shoots back
enum class Doing : u8 { Waiting, Closing, Attacking, BreakingOff, Fleeing, LookingBack, Dodging, Landing, Moving, Holding, Searching };
enum class Duty : u8 { Hunt, Guard, Hold };           // Hunt: goes after any enemy. Guard: fights near its post and comes back to it. Hold: never leaves it
enum class FireRule : u8 { Free, Answer, Hold };      // Answer: only at a side that hit it. Hold: at nobody but missiles
struct Pilot {
    Stance stance{};
    bool manned{};             // the player has the controls
    Doing doing{};
    EntityRef foe;             // whom it fights or runs from
    EntityRef hit_by;          // who hit it last, and for which side
    std::string angry_at;
    float angry_s{};           // how much longer it holds that against them
    float hurt_s = 1e3f;       // since the last hit
    bool settled{};
    DVec3 home;                // it stays around here while there is nothing to do
    Vec3 way{0, 0, -1};        // where it goes while breaking off, in system axes
    float timer_s{};           // until it changes its mind
    u32 run{};                 // counts its attacks, so that each goes for another spot
    // How the captain of a great ship lays it: from the line to the foe, round to the right, up, and rolled over to the right.
    float lie_deg{}, lie_up_deg{}, lie_roll_deg{};
    Vec3 seek;                 // where it would rather be, seen from here, to get at the worn side of its foe, in system axes; 0 to 1 long
    // The part of a great foe that this run goes for: a block of its hull and the spot on it, in the foe's frame.
    i32 spot_zone = -1;
    Vec3 spot;
    u32 spot_run{};
    float missile_wait_s{};    // until it sends off more missiles
    Duty duty{};
    FireRule fire{};
    // Its post is `home`: where it was last ordered to.
    float post_m{};            // how far round it an area to guard reaches; 0: the usual distance
    bool post_faces{};         // and which way it lies there
    Quat post_rot;
};

// What a commander told a ship to do. In one list, in the order given; the first one of a ship is the one it carries out. See docs/04-control/fleet/orders.md.
enum class OrderKind : u8 { Move, Attack, Protect, Circle };
struct Order {
    u64 id{};
    EntityRef ship, target;    // target: whom to attack or protect
    OrderKind kind{};
    DVec3 at;                  // the place to go to; for Protect the place beside the target, in its frame. For Circle how far along the circle (x) and how high (y)
    bool faces{};              // and lie there like this:
    Quat face;
    float radius_m{};          // Move: then guard this area. Circle: how wide
    float pace_mps{};          // no faster than this, so that a group stays together; 0: its own speed
    float lost_s{};            // Attack: how long nobody has seen the target
    bool done{};
};
const TypeDef& order_type();
// The standing order of one squadron of a hangar. Without one it hunts. See docs/04-control/fleet/squadrons-and-drones.md.
enum class WingTask : u8 { Hunt, Attack, Protect, Circle, Home };
struct Wing {
    EntityRef hangar;
    u32 number{};              // within its hangar, from 0
    WingTask task{};
    EntityRef target;          // whom to attack, protect or circle
};
const TypeDef& wing_type();
// What one side knows of a ship of another. See docs/02-simulation/ship-systems/sensors.md.
enum class Sight : u8 { None, Signal, Track, Known };  // Signal: something is about there. Track: seen, but not what it is. Known: type and name
struct Contact {
    std::string side;          // who knows it
    EntityRef ship;
    Sight now{}, best{};       // best: what was found out before; it is not forgotten while the contact lasts
    DVec3 at, velocity_mps;    // where it is, or was last seen
    float error_m{};           // how far off that may be
    float age_s{};             // since it was last seen
};
const TypeDef& contact_type();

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
