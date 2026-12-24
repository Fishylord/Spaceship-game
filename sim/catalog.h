// Ship types as read from data/ships/<id>/: layout.json (3D zones), ship.json (mass, engines, handling) and shape.json (what can be hit).
// A catalogue depends only on the texts it was made from, so a replay can carry its own.
#pragma once
#include "base/reflect.h"
#include "sim/components.h"
#include "sim/shape.h"

namespace ssg {

struct ZoneBox {  // one 3D block of the hull, in engine axes
    std::string id, holds;
    std::vector<std::string> apart;             // touches these, without mirror endings, but is not joined to them
    Vec3 low, high;
    double mass_kg{};
    float strength = 1, structure{};
    std::string material;                       // in data/materials.json
    float armour = 1, damage = 1;               // times the ship's armour; times the harm done
    u32 faces{};                                // reinforced sides, a bit each: fwd, aft, left, right, up, down
    float face_armour = 1, face_damage = 1;     // for hits on those, on top
};
struct Material { std::string id, name; std::array<float, 5> takes{1, 1, 1, 1, 1}; float warms = 1, melts = 1, chars = 1; u32 bare = 0x8b9096; };
extern const std::array<std::pair<const char*, Vec3>, 6> kFaces;  // the order of ZoneBox::faces
struct ModuleType {  // a machine inside a zone
    std::string id, name;
    ModuleKind kind{};
    u32 zone{};
    Vec3 pos_m;
    float hp{}, size_m{};
    u32 covers{};                               // shield projector: which sides, a bit each as in Shield::kEnergy
    float boost{};                              // what it adds to them
    float explodes{}, blast_radius_m{};         // share of the whole hull's structure that its explosion does as damage
};
struct Joint { u32 a{}, b{}; };                 // two zones that touch
struct EngineType {
    std::string id;
    Vec3 pos_m, axis;
    float force_max_n{}, gimbal_deg{}, gimbal_dps{}, reverse_frac{};
    float radius_m{}, length_m{};  // for pictures only
    u32 glow = 0xff945e;           // colour of its flame, 0xRRGGBB
    bool thruster{};
};

struct GunType {
    std::string id, weapon;
    Vec3 pos_m;
    std::vector<std::string> can_fit;  // what the pilot can switch to
};
struct LauncherType {
    std::string id, weapon;
    Vec3 pos_m, axis{0, 0, -1};
    u32 rounds = 1;                // it holds when full
    float restock_s{};             // see Launcher
    float hp = 1;
    i32 hatch = -1;                // in ShipType::tube_hatches: these have to be open first
};
struct HatchType {  // doors in front of a group of tubes
    std::string id, name;
    float open_s = 1;
};
struct HangarType {
    std::string id, name, craft;   // craft: a ship type
    u32 zone{}, count{}, most_out{};  // how many it carries, and lets out at a time
    Vec3 pos_m, out;               // the middle of its opening, and the way out
    float launch_s{}, launch_mps{}, service_s{}, catch_m{}, most_m{};  // most_m: the length of the largest ship that fits in
    float doors_s{}, hatch_s{};    // how long its doors take to open; 0: it has none
    u32 hatch_for{};               // this many craft at once leave by the hatch
};
struct DoorType {  // a piece of the hull that swings or slides aside to open a hangar, or to free a group of tubes
    std::string id, hangar_id, tubes_id;
    u32 hangar = ~0u, zone{};      // no two doors share a zone
    i32 tubes = -1;                // or in ShipType::tube_hatches
    i32 on = -1;                   // the door it sits in and moves with
    bool hatch{};                  // opens with the hatch of its hangar, not with its doors
    Vec3 pivot, axis{0, 1, 0}, slide;
    float swing_deg{};
    HitShape shape;                // shut
    std::vector<SolidBody> bodies;
};
struct LampType {  // lights up the hull round it
    Vec3 pos_m;
    u32 colour{};                  // 0xRRGGBB
    float reach_m{}, size_m{}, strength{};  // strength: how bright a wall is at a quarter of its reach; sunlight is about 1
    i32 zone = -1, hangar = -1;    // goes out with this part; seen only through the doors of this hangar
};
constexpr u32 kMostDoors = 12;
struct HullState { ZoneSet gone; std::array<float, kMostDoors> open{}; };  // what a hull looks like now: lost zones, and how far each door is open
struct Placed {  // a turn about the origin, then a shift
    Quat turn; Vec3 at;
    Vec3 operator()(Vec3 p) const { return rotate(turn, p) + at; }
    Vec3 back(Vec3 p) const { return rotate(conjugate(turn), p - at); }
};
struct TurretKind {
    std::string id, name;
    float hp{}, reach_m{};         // reach_m: of a ball round its foot that holds it
    HitShape shape;                // of the house, looking forward, standing on its -y side
    HitShape guns;                 // of the barrels when level; they tilt about the pivot
    std::vector<SolidBody> house;  // what ships bump into
    std::string weapon;            // in data/weapons.json; empty: it cannot shoot
    float turn_dps{}, turn_dps2{}, raise_dps{}, lowest_deg{}, highest_deg{};
    float own_tighten_s = -1, own_tighten_to = -1;  // from its file; below 0: its weapon's
    std::string own_role;
    float tighten_s = 10, tighten_to = 0.3f;        // as in WeaponType
    float spread_at(float ranged) const { return 1 - (1 - tighten_to) * ranged; }
    std::string role;              // whom it likes to shoot at: a name in "roles" of data/weapons.json
    std::array<float, 16> likes{}; // by the target's class, and for missiles
    float likes_missiles{};
    Vec3 pivot;                    // of the barrels, in the frame of the house
    std::vector<Vec3> muzzles;     // when level
};
constexpr int kArcSteps = 72;      // one value every 5 degrees round the turret, from straight behind over the left
struct TurretType {
    std::string id; u32 kind{}, zone{}; Vec3 pos_m, up; float heading_deg{};
    u32 battery{};  // turrets of one weapon that stand close together. They fire at the same section of a great target
    // How far the barrels must be raised, in degrees: so that a shot does not hit the own ship, and so that they do not touch it.
    // 99: no way. Worked out when the model is built.
    std::array<i8, kArcSteps> shot_free{}, barrel_free{};
};
float arc_at(const std::array<i8, kArcSteps>& arc, float turn_deg);  // the stricter of the two nearest directions

// What a shot does when it arrives. A weapon may combine all of them; the type decides shields and ricochets.
enum class DamageType : u8 { Plasma, Piercing, PiercingExplosive, Explosive, Flak };
// How a missile flies. See docs/02-simulation/weapons/guided-weapons.md
struct MissileFlight {
    float hp = 10, size_m = 1;                // size_m: how far from its middle a shot still hits it
    float eject_mps = 20, eject_s = 0.3f;     // pushed out of its tube, before the motor lights
    float thrust_mps2{}, burn_s{}, life_s{};  // burn_s x thrust is all the change of speed it has in its tank
    float vector_dps{};                       // how fast it swings round by turning its nozzle: only while the motor burns
    float jet_dps{}, jet_mps2{};              // and by jets on its sides, which can also push it sideways; 0: it has none
    float fin_dps{}, drag{};                  // fins bite and drag slows only in air. drag: 1/m at sea level
    float turn_s = 0.3f;                      // to build up a turn
    float see_deg = 50, see_m = 5000;         // half the cone its seeker sees, and how far
    float lock_s = 1, lock_deg = 20;          // before it can be sent off: how long the target must be in view, and how far off its tube
    float remember_s = 1;                     // it goes on like this after losing sight, then it gives up
    float lead = 4;                           // how hard it chases the line of sight
    float body_m = 2;                         // its length, for the picture
};
struct WeaponType {
    std::string role;  // whom it is meant for: a name in "roles"
    std::optional<MissileFlight> flight;
    std::string id, name;
    u32 code{};  // from the id, so that saved shots survive changes to the list
    DamageType type{};
    float tighten_s = 10, tighten_to = 0.3f;           // from a turret: seconds of steady fire that take away 63% of the spread it can lose, and the share that always stays
    float speed_mps{}, range_m{}, interval_s{}, spread_deg{}, swing_deg{}, shell_kg{};
    float pierce{}, blast{}, heat{};
    float penetration_mm{}, depth_m{};                 // of the piercing part, once inside
    float blast_radius_m{}, fuse_depth_m{};            // fuse_depth_m: how far inside it bursts
    float proximity_m{};                               // bursts this far in front of a target
    float shield = 1, rip = 1;                         // on top of what its damage type does to shields
    u32 layers = 1;                                    // of a shield it can break, one after the other
    u32 fragments{};                                   // thrown forward in a cone when it bursts
    float fragment_damage{}, fragment_mm{}, cone_deg{};
    u32 colour{};                                      // 0xRRGGBB
    float length_m{}, width_m{};
};
struct ShipClass {  // how hard ships of this class hit others
    std::string id, name;
    std::map<std::string, float> harm, through;  // by the target's class. through: at least this share gets past its armour
};
struct WeaponRules {
    std::vector<ShipClass> classes;
    const ShipClass* ship_class(std::string_view id) const { const auto it = std::ranges::find(classes, id, &ShipClass::id); return it == classes.end() ? nullptr : &*it; }
    std::map<std::string, std::map<std::string, float>> roles;  // how much guns of a role like targets of a class, and "missile"
    float liking(const std::string& role, const std::string& target_class) const {
        const auto r = roles.find(role);
        if (r == roles.end()) return 1;
        const auto c = r->second.find(target_class);
        return c == r->second.end() ? 1.f : c->second;
    }
    struct { float dodge_s = 3, crowd = 6, give_up_s = 3, closing_only = 1, trail_s = 20, trail_light = 0.3f; } missiles;  // trail_s, trail_light: the faint line that every missile leaves, only for the picture
    struct Type { float shield = 1; bool ricochets = false; float rip = 1, mark = 1; };
    std::array<Type, 5> types;
    struct { float kelvin_per_heat = 625, soften_k = 800, melt_k = 1800, melt_whole_plate_k = 1500, soft_share = 0.7f, patch_m = 20, cool_s = 4, shield_heat = 0.5f, shield_cool_s = 6; } heat;
    struct {
        float find_deg = 15, keep_deg = 22, range_factor = 1.2f, manoeuvre_memory_s = 1.2f, evasion_calm = 0.12f, evasion_jinking = 0.45f, track_error_mrad = 6, track_floor = 0.2f, track_settle_s = 1,
              speed_error = 0.01f, own_turn_error = 0.02f, accel_smooth_s = 0.2f, silhouette_fill = 0.23f, fixed_area = 0.4f, fixed_area_large = 0.75f;
    } aim;
    struct {  // how a shield breaks where it is hit, and grows back. See docs/02-simulation/defence-damage/shields/shield-net.md
        float cell_m = 0.11f, cell_power = 0.5f, weak_hold = 0.35f, share = 0.4f, edge_rip = 0.35f, edge_reach = 0.35f, form_at = 0.2f, heal_per_s = 0.1f, heal_join = 1.5f, heal_cost = 0.3f;
        float cell_size(float ship_radius_m) const { return cell_m * std::pow(ship_radius_m, cell_power); }
    } net;
    struct {  // what happens to a hull. See docs/02-simulation/defence-damage/hull-breakup.md
        float joint_share = 0.4f, loose_below = 0.35f, separate_mps = 4, separate_small_mps = 20, fuse_s = 3, power_floor = 0.35f, module_share = 0.6f, most_wrecks = 48;
        float mark_m = 0.26f, mark_power = 0.5f, most_marks = 260;
    } hull;
    struct {
        float on_target_deg = 0.6f, choose_s = 0.5f, lock_range_factor = 3, aim_error_mrad = 4;
        float range_forget_s = 20, range_shift_keep = 0.6f, range_dodge = 0.5f, range_turn = 0.5f;  // finding the range. See docs/02-simulation/weapons/turrets/aiming-and-arcs.md
        float battery_size = 6, section_s = 2, section_keep = 1.6f, section_share = 0.4f, section_join = 0.5f, section_worn = 2.5f, section_hurt = 1.5f, section_gutted = 0.5f, section_size = 0, section_large = 0.15f;
    } turrets;
    struct {  // ships that fly themselves
        float guard_m = 6000, arrive_share = 0.1f;  // how far from its post a ship goes to fight; how near to a place, in its own lengths, counts as there
        float sight_m = 60000, flee_m = 9000, calm_s = 30, fight_share = 0.4f, pass_m = 220, turn_back_m = 1700, look_back_s = 3, run_s = 6;
        float angle = 1, angle_every_s = 2, angle_keep = 0.08f, angle_stern = 3, angle_small = 0.15f, angle_range = 0.6f, angle_turn = 0.25f, angle_tubes = 0.25f;
        float seek_worn = 0.35f, seek_s = 20, spot_dice = 0.5f, torpedo_worn = 0.25f, torpedo_anyway = 0.35f, home_hull = 0.4f, home_m = 15000;
    } pilots;
    struct {  // who sees whom. See docs/02-simulation/ship-systems/sensors.md
        float base_m = 53000, own_power = 0.08f, their_power = 0.08f, know_share = 0.7f, signal_factor = 1.5f, quiet = 0.9f, remember_s = 45, signal_error = 0.2f, signal_s = 6;
        float reach(float own_radius_m, float their_radius_m, float glow) const { return base_m * std::pow(own_radius_m * 0.1f, own_power) * std::pow(their_radius_m * 0.1f, their_power) * (quiet + (1 - quiet) * glow); }  // glow: how hard its engines run, 0 to 1
    } sight;
};
const std::array<const char*, 5>& damage_type_names();

struct ShipType {
    std::string id, name, file, ship_class;
    float length_m{}, width_m{}, height_m{};
    float hull_structure{};
    float caution = 1;             // of its captains: times how much they care about worn sides
    std::vector<ZoneBox> zones;
    double mass_kg{};              // full load; 0 if there is no ship.json
    DVec3 dry_moment;              // sum of mass x position, without fuel
    SymMat3 dry_inertia;           // about the ship's origin, without fuel
    double fuel_kg{}, endurance_s{};
    Vec3 fuel_at, fuel_size;
    std::vector<EngineType> engines;
    std::optional<Handling> handling;  // ships without one cannot be flown yet
    Torquers torquers;
    std::vector<GunType> guns;
    std::vector<LauncherType> launchers;
    std::vector<HatchType> tube_hatches;
    std::vector<HangarType> hangars;
    std::vector<DoorType> doors;
    std::vector<LampType> lamps;
    u32 gun_rounds{};              // for all fixed guns together; 0: as good as endless
    u32 class_index = 15;          // of its class in WeaponRules::classes
    float armour_mm{}, engine_hp{}, gun_hp{};
    Shield shield;                 // strength 0: none. Its powers are those with every projector lost
    std::array<float, 6> side_power{1, 1, 1, 1, 1, 1};  // stronger and weaker sides
    std::vector<ModuleType> modules;
    std::vector<Joint> joints;
    HitShape shape;                // what shots hit: shape.json, or the zone boxes
    std::vector<SolidBody> bodies; // the same as convex bodies, for collisions
    u32 batteries{};
    float best_bearing_deg{}, gun_range_m{}, fire_power{};  // where most of its turrets can fire: 0 over the bow, 90 to the side; and how far they reach on average. fire_power: damage a second of all of them
    Vec3 low, high;                // the box that holds the hull
    std::vector<Vec3> outermost;   // the points of the hull that stick out furthest, looking from any side
    Json fit;                      // how closely the shape follows the model, as measured when it was built
    std::vector<TurretKind> turret_kinds;
    std::vector<TurretType> turrets;
    Json visual, cameras;          // for the renderer
    float radius_m{};              // of a ball around the origin that holds the whole hull
    std::optional<ShapeHit> first(DVec3 from, DVec3 to, const HullState& now = {}) const;  // the first surface a path crosses: hull or doors, not turrets
    Placed door_place(u32 door, const HullState& now) const;                              // from where a door is when shut to where it is now
    const DoorType* door_in(u32 zone, u32* index = nullptr) const;
    Vec3 when_shut(u32 zone, Vec3 at, const HullState& now) const;                         // marks on a door are kept where they are when it is shut
    bool armed() const { return std::ranges::any_of(turret_kinds, [](const TurretKind& k) { return !k.weapon.empty(); }); }  // with turrets that shoot
    u64 content_hash{};
    Json json() const;

    Mass mass_with(double fuel_kg_now, ZoneSet gone = {}) const;
    Mass without(Mass whole, ZoneSet gone) const;  // of the same ship with those zones missing
};

struct Catalog {
    std::map<std::string, ShipType> ships;
    std::map<std::string, WeaponType> weapons;
    std::map<std::string, Material> materials;
    const Material& material(const std::string& id) const;  // plain steel if there is no such
    WeaponRules rules;
    const WeaponType* weapon(const std::string& id) const { const auto it = weapons.find(id); return it == weapons.end() ? nullptr : &it->second; }
    const WeaponType* weapon(u32 code) const { for (const auto& [id, w] : weapons) if (w.code == code) return &w; return nullptr; }
    std::map<std::string, std::string> texts;  // by path below data/, such as ships/tie_ln/ship.json
};

struct CatalogLoad {
    std::shared_ptr<const Catalog> catalog;
    std::vector<std::string> changed;  // ship ids that are new or different
    std::vector<Error> errors;         // one per problem; that ship keeps its old values
};
std::map<std::string, std::string> read_catalog_texts(const fs::path& data_folder);
CatalogLoad build_catalog(std::map<std::string, std::string> texts, const Catalog& previous);
inline CatalogLoad load_catalog(const fs::path& data_folder, const Catalog& previous) { return build_catalog(read_catalog_texts(data_folder), previous); }

float turn_gain(const Handling& h);  // how hard the flight computer chases a turn rate, 1/s: slower than the thrusters

}  // namespace ssg
