// What the simulation hands to the renderer: a copy of everything that can be seen, made after every tick.
#pragma once
#include "access/access.h"
#include "sim/weapons.h"

namespace ssg {

struct SceneEngine {
    Vec3 pos_m, axis;  // axis: the direction it pushes the ship, with its nozzle swung
    float output_frac{}, force_max_n{};
    bool thruster{};
    float radius_m{};
    u32 glow = 0xff945e;
};
struct SceneTurret { u32 index{}; float health_frac = 1, turn_deg{}, raise_deg{}, turn_dps{}, raise_dps{}, loaded = 1, aim_m{}; TurretState state{}; };
struct SceneNet { u64 ship{}; i32 side{}; Vec3 at, normal; float whole{}, quiet_s{}; u32 torn{}, seed{}; bool solid = true; u32 layer{}, under{}; };  // under: how many layers lie below it. torn: a bit for each neighbour that is a hole
struct SceneScar { u64 ship{}; u32 zone{}, kind{}; Vec3 at, normal; float size_m{}, depth{}, heat{}; double at_s{}; };  // at_s: simulated time of the last hit there
struct SceneOrder { u64 id{}, target{}; OrderKind kind{}; DVec3 at; bool faces{}; Quat face; float radius_m{}; };
struct SceneHangar { std::string name; u32 stored{}, out{}, wanted{}; bool lost{}, recall{}, has_doors{}; float doors{}; DoorOrder order{}; u64 id{}; u32 index{}, squads{}; std::vector<std::pair<WingTask, u64>> wings; };  // wings: the order of each squadron, and whom it is about
struct SceneContact { u64 id{}; Sight now{}, best{}; std::string name; const ShipType* type{}; DVec3 at, velocity; float error_m{}, age_s{}; };  // what is known of a ship that cannot be seen now. type: null if not known
struct SceneShip {
    u64 id{};
    std::string path, side, foe;    // foe: the path of whom its pilot is after
    Stance stance{};
    Doing doing{};
    bool manned{};
    const ShipType* type{};         // kept alive by the scene's catalogue
    DVec3 pos0, pos1;               // before and after the newest tick
    Quat rot0, rot1;
    DVec3 velocity;                 // of the centre of mass
    Vec3 spin_radps;                // in system axes
    Vec3 com_m;
    bool touched{};                 // hit something this tick, so its path cannot be guessed ahead
    std::vector<SceneEngine> engines;
    std::vector<SceneTurret> turrets;
    bool can_fly{};
    Helm helm;
    Handling handling;
    bool has_guns{}, destroyed{};
    HullState now;                  // zones that have broken off, and how far its hangar doors are open
    bool wreck{};                   // a piece of a ship
    bool inside{};                  // in a hangar, out of sight
    BerthPhase berth{};
    bool asked{};                   // wants to land
    u64 home{}, bay{};              // the ship that carries it, and the hangar there
    u32 place{};                    // in the squadrons of that hangar
    bool called{}, own_order{};     // it is to come home; it was told something apart from its squadron
    u32 missiles{}, launchers{};    // loaded, and tubes that work
    u32 hangars{};                  // that still work
    bool doors{};                   // of a hangar are open, or opening
    bool recalled{};                // its craft are on their way home, to stay
    FireControl fire;
    bool shielded{};
    std::vector<SceneOrder> orders;  // the first one is being carried out
    std::vector<SceneHangar> bays;
    Duty duty{};
    FireRule fire_rule{};
    float engines_frac = 1;         // how much of its main thrust still works
    float hull_frac = 1, shield_frac = 0;  // shield: of the weakest facing, 0 without one
};
struct SceneShot { DVec3 pos, velocity; u32 colour{}; float length_m{}, width_m{}, age_s{}; };
struct SceneMissile {
    u64 id{}, target{}, owner{};
    const WeaponType* type{};       // kept alive by the scene's catalogue
    std::string side;
    DVec3 pos, velocity;
    Vec3 nose, turn_radps, jets;
    float push{}, age_s{};
    bool sees{};
};
// What a missile leaves behind. It outlives the missile: bright smoke while and where the motor burnt, then a faint line.
struct TrailPoint { DVec3 at; double born_s{}; bool burnt{}, settled{}; };  // at: from the trail's origin
struct SceneTrail {
    u64 missile{}, owner{};         // missile 0: it is gone
    u32 weapon{};
    const WeaponType* type{};
    DVec3 origin, drift;            // drift: the smoke goes on with the ship that fired for a moment, then it stays where it is
    std::vector<TrailPoint> points; // newest first
};
struct SceneFlash { Flash flash; double at_s{}; u32 seed{}; };  // at_s: simulated time
struct SceneEvent { std::string type, subject, text; };  // short messages for the player; none is ever skipped. missile.struck: the subject's own missile hit someone

struct Scene {
    u64 tick{};
    double made_s = 0, input_s = 0;  // real time: when this was made, and the newest player input in it
    bool paused{};
    double speed = 1, achieved = 0;
    std::shared_ptr<const Catalog> catalog;
    std::vector<SceneShip> ships;
    std::vector<SceneShot> shots;
    std::vector<SceneMissile> missiles;
    std::vector<SceneTrail> trails;
    std::vector<SceneNet> net;
    std::vector<SceneScar> scars;   // grouped by ship
    std::string eyes;               // the side whose eyes these are: other ships are only here if it sees them. Empty: everything is
    std::vector<SceneContact> contacts;  // what that side knows of the rest
    const SceneShip* find(u64 id) const { const auto it = std::ranges::lower_bound(ships, id, {}, &SceneShip::id); return it != ships.end() && it->id == id ? &*it : nullptr; }
    const SceneShip* find(std::string_view path) const {
        for (const auto& s : ships) if (s.path == path) return &s;
        return nullptr;
    }
};

// Three copies: one being written, one ready, one being drawn. Neither side ever waits for the other.
template <class T>
class TripleBuffer {
public:
    T& back() { return slots_[back_]; }
    void publish() { back_ = middle_.exchange(back_ | kFresh) & 3; }
    bool take() {  // true if there is a newer one
        if (!(middle_.load() & kFresh)) return false;
        front_ = middle_.exchange(front_) & 3;
        return true;
    }
    const T& front() const { return slots_[front_]; }

private:
    static constexpr u32 kFresh = 4;
    std::array<T, 3> slots_{};
    u32 back_ = 0, front_ = 2;
    std::atomic<u32> middle_{1};
};

struct Pose { DVec3 pos; Quat rot; };

class SceneFeed {
public:
    explicit SceneFeed(Access& access);
    ~SceneFeed();
    // Drawing side.
    void begin_frame(double now);                       // takes the newest state and moves the smooth clock on
    const Scene& scene() const { return buffer_.front(); }
    Pose pose(const SceneShip& ship, bool ahead) const; // ahead: guessed forward to now, for the ship being flown; else a tick behind, exact
    std::vector<SceneEvent> take_events();
    std::vector<SceneFlash> take_flashes();
    void see_as(std::string side) { std::scoped_lock lock(mutex_); eyes_ = std::move(side); }  // from the next state on; empty: everything
    double now() const { return clock_.at; }           // the smooth clock

    // The smooth clock, on its own so that it can be tested. Seconds of simulated time, 0 to 1.5 ticks past the newest state.
    struct Clock {
        double at = 0;
        void advance(double real_dt, double now, double state_s, double made_s, double speed, bool paused);
    };

private:
    void write();
    Access& access_;
    TripleBuffer<Scene> buffer_;
    void leave_trails(Scene& s, u64 before);
    u32 swept_ = 0;
    struct Trail { SceneTrail shown; TrailPoint tail; };  // tail: where the missile was last
    std::unordered_map<u64, Trail> trails_;  // by missile
    std::unordered_map<u64, std::pair<DVec3, Quat>> before_, now_;  // simulation side: poses of the last two ticks
    u64 tick_ = ~u64(0), seen_event_ = 0;
    std::mutex mutex_;
    std::string eyes_;
    std::vector<SceneEvent> events_;
    std::vector<SceneFlash> flashes_;
    u32 flash_count_ = 0;
    Clock clock_;
    double last_frame_ = 0;
};

inline Pose guess_ahead(const SceneShip& s, double dt) {
    const Quat turn = to_float(rotation(to_double(s.spin_radps) * dt));
    const Quat rot = normalized(turn * s.rot1);
    const DVec3 com = s.pos1 + rotate(to_double(s.rot1), to_double(s.com_m)) + s.velocity * dt;
    return {com - rotate(to_double(rot), to_double(s.com_m)), rot};
}

}  // namespace ssg
