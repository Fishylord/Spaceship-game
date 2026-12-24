// Shots, what they do when they hit, and the computer that adjusts fire. Runs after movement, once a tick.
#pragma once
#include "sim/motion.h"

namespace ssg {

struct Flash {  // for the picture only
    enum Kind : u8 { Muzzle, Hull, Shield, Ricochet, Burst, Cone, Lost } kind{};
    u64 ship{};          // it sticks to this ship; 0: it stands in space
    DVec3 at;            // in the ship's frame, or in the system
    Vec3 along, drift;   // surface normal or direction of flight; drift: velocity in the system
    float size_m{}, heat{};
    u32 colour{};
    u32 weapon{};        // the code of what fired, for its sound
};

// Where a target can be by the time a shot arrives.
struct Prediction {
    DVec3 at;                       // from the shooter to the middle of the area, system axes
    double flight_s{};
    double rr{}, ru{}, uu{};        // spread across the line of fire along `right` and `up`, m2
    DVec3 right, up;
    double chance{};                // that one shot aimed inside this area hits
};
struct Track {                      // everything the computer knows
    DVec3 to_target, velocity;      // both relative to the shooter
    DVec3 accel;                    // of the target, as seen
    DVec3 reach_mps2;               // the most the target can accelerate, along its own right, up and forward axes
    DQuat target_rot;
    DVec3 target_size;              // width, height, length
    double own_turn_radps{}, track_s{};
    double area = 1, aim_error_mrad = 0, spread = 1;  // area: how much of the area shots are spread over. aim_error_mrad: of the mount. spread: of gun and mount, once the range is found
};
double distance_to_box(Vec3 p, Vec3 low, Vec3 high);
Prediction predict(const Track& track, const WeaponType& weapon, const WeaponRules& rules);

// How worn a shield is round a spot of a hull: 0 whole, 1 all gone, over all its layers.
float shield_wear(const World& world, u64 ship, entt::entity e, const ShipType& type, Vec3 at, Vec3 normal);
// The blocks of a great ship that can be seen from somewhere, and how much each is worth shooting at: more where the shield is worn,
// where the hull is hurt, where something important lies behind it, and where it is seen face on.
struct Section { u32 zone{}; Vec3 spot, normal; float worth{}; };
std::vector<Section> sections_seen(const World& world, const Rig& rig, const ShipType& type, const HullState& now, DVec3 eye);
// One of them for somebody who makes up its own mind. dice: 0 always the best, 1 almost any.
std::optional<Section> pick_section(const World& world, const Rig& rig, const ShipType& type, const HullState& now, DVec3 eye, u64 who, u32 run, float dice);

class Battle {
public:
    Battle(World& world, Jobs& jobs) : w_(world), jobs_(jobs) {}
    void run();

private:
    struct Body { const Rig* rig; const Move* move; const ShipType* type; DVec3 at0, at1; DQuat rot0, rot1; HullState now; };
    struct Touch { double when{}; Vec3 normal; u32 zone{}; entt::entity turret = entt::null; };
    struct Strike { u32 shot{}, body{}; Touch touch; DVec3 at, along; bool early{}; i32 missile = -1; };  // missile: it meets one of those, not a ship
    struct Blow { DamageType type; float pierce, blast, heat, penetration_mm, depth_m, radius_m, fuse_depth_m, shield, rip; u32 colour; float harm = 1, through = 0; u32 layers = 1; };  // harm, through: by the classes of the two ships

    void run_missiles();
    void steer(Missile& m, const WeaponType& weapon) const;
    void blow_up(const Missile& m, const WeaponType& weapon, const Body* body, const Touch* touch, DVec3 at, DVec3 along);
    void launch(const Body& me, FireControl& fc, const Body* target);
    Vec3 place_of(entt::entity part) const;
    std::optional<Touch> touch(const Body& body, DVec3 from, DVec3 to) const;
    Vec3 way_round(const Body& own, const Missile& m, DVec3 wanted, double far) const;
    void strike(const Strike& hit, std::vector<u8>& gone);
    enum class Outcome { Stopped, Shielded, Glanced };
    Outcome hurt(const Body& body, DVec3 at, DVec3 along, const Touch& touch, Blow blow, u64 cause);
    float through_shield(const Body& body, DVec3 at, DVec3 along, Vec3 normal, const Blow& blow, float amount);
    u32 facing_of(const Body& body, const Shield& shield, DVec3 at) const;
    NetCell* patch(u64 ship, i32 side, i32 q, i32 r, i32 layer);
    NetCell* patch_or_new(const Body& body, i32 side, i32 q, i32 r, i32 layer, float cell_m, Vec3 near);
    i32 net_side(const Body& body, i32 layers, DVec3 at, DVec3 along, Vec3 normal, float cell_m);
    void grow_net();
    void burst(const Body* by, DVec3 at, DVec3 velocity, const WeaponType& weapon, const Shot& shot, float scale);
    void wound(const Body& body, entt::entity zone, float amount);
    void hurt_part(const Body& body, entt::entity part, float amount);
    void lose(const Body& body);
    void silence(const Body& body, const std::function<bool(entt::entity)>& in);
    void hurt_module(const Body& body, entt::entity module, float amount);
    void run_modules(const Body& body);
    void blast_inside(const Body& body, DVec3 centre, float power, float radius, float focus = 1);
    void mark(u64 ship, u32 zone, u32 kind, Vec3 at, Vec3 normal, float size, float depth, float heat);
    void break_up();
    void hurt_turret(const Body& body, entt::entity turret, float amount);
    entt::entity zone_at(const Body& body, Vec3 p) const;
    entt::entity zone_of(const Body& body, u32 index) const;
    void recover();
    void shoot();
    std::pair<float, float> between(u64 shooter, const Body& target) const;
    bool friend_in_line(const Body& me, DVec3 from, DVec3 way, double reach) const;
    static DVec3 looked_at(const Body& me, const FireControl& fc) { return to_double(fc.look) - rotate(me.rot1, me.move->com_m); }  // from the centre of mass, as everything here is
    const Body* body_of(u64 id) const { const auto it = by_id_.find(id); return it == by_id_.end() ? nullptr : &bodies_[it->second]; }
    void aim_battery(const Body& me, const Body& at, std::vector<entt::entity> guns);
    void run_turrets(const Body& me, FireControl& fc, const Body* target, const Prediction* guess);

    World& w_;
    Jobs& jobs_;
    std::vector<Body> bodies_;
    std::map<std::string, std::vector<u8>, std::less<>> seen_by_;  // whom each side sees, by place in bodies_
    std::unordered_map<u64, u32> by_id_;
};

}  // namespace ssg
