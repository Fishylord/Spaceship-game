// The whole simulated state, with no global variables, so a second world can exist beside the first.
#pragma once
#include "base/jobs.h"
#include "sim/catalog.h"
#include "sim/components.h"
#include "sim/motion.h"
#include "sim/weapons.h"

namespace ssg {

constexpr double kTickSeconds = 1.0 / 60.0;

struct Event {
    u64 id{}, tick{}, cause{};
    std::string type, subject;
    Json data;
};

struct StateHash {
    u64 tick{}, total{};
    std::vector<std::pair<std::string, u64>> sections;  // one per component type, so a mismatch says where to look
    Json json() const;
};

class World final : public RefResolver {
public:
    explicit World(u64 seed = 1);
    ~World();

    entt::registry reg;
    u64 tick = 0;  // the tick about to run
    u64 seed;
    std::shared_ptr<const Catalog> catalog = std::make_shared<Catalog>();
    std::vector<Event> events;  // since they were last collected
    std::vector<Shot> shots;    // in the order they were fired
    std::vector<Missile> missiles;  // the same for guided ones
    float air = 0;              // how thick the air is: 0 in space, 1 at sea level. So far only missiles feel it
    std::vector<NetCell> net;   // worn and broken patches of shields, in the order they were first worn
    std::vector<Scar> scars;    // what hits have left on hulls, grouped by ship
    std::vector<Order> orders;  // what commanders told ships to do, in the order given
    std::vector<Wing> wings;    // what squadrons are told, in the order in which they were first told something
    std::vector<Contact> contacts;  // what each side knows of the others, by side and ship
    std::vector<Flash> flashes; // what the last tick's hits and bursts look like; not part of the state
    u32 swept = 0;  // how often everything was removed at once. Not saved: it tells the picture to forget what it remembers

    // Entities are known outside by a stable id that is never reused.
    u64 create(std::string group, std::string id, u64 parent = 0);
    void destroy(u64 id);  // and everything that belongs to it
    entt::entity find(u64 id) const;
    std::vector<u64> children(u64 id) const;
    template <class T> const T* get(u64 id) const {
        const auto e = find(id);
        return e == entt::null ? nullptr : reg.try_get<T>(e);
    }
    template <class T> T* find_part(u64 id) {  // for gameplay commands, which are not undone
        const auto e = find(id);
        return e == entt::null ? nullptr : reg.try_get<T>(e);
    }
    const std::vector<std::pair<u64, entt::entity>>& ordered() const;  // by id: the order every system uses

    const std::map<std::string, u64, std::less<>>& paths() const { return paths_; }
    std::string path_of(u64 id) const override;
    u64 id_of(std::string_view path) const override;
    std::vector<std::string> similar_paths(std::string_view path) const override;

    void emit(std::string type, u64 subject, Json data = nullptr, u64 cause = 0);
    const NetCell* patch(u64 ship, i32 side, i32 q, i32 r, i32 layer = 0) const {
        if (net_table_.count() != net.size()) net_table_.rebuild(net);
        return net_table_.find(net, ship, side, q, r, layer);
    }

    const Contact* contact(std::string_view side, u64 ship) const;  // null: it knows nothing of it
    Sight sees(std::string_view side, u64 ship) const { const Contact* c = contact(side, ship); return c ? c->now : Sight::None; }
    const Order* order_of(u64 ship) const { for (const Order& o : orders) if (o.ship.id == ship) return &o; return nullptr; }  // the one it carries out
    Wing* wing(u64 hangar, u32 number);  // null: it was never told anything
    void give(Order o) { o.id = next_shot_++; orders.push_back(o); }
    void launch(Shot shot) { shot.id = next_shot_++; shots.push_back(shot); }
    void send_off(Missile m) { m.id = next_shot_++; missiles.push_back(std::move(m)); }
    const Missile* missile(u64 id) const { const auto it = std::ranges::lower_bound(missiles, id, {}, &Missile::id); return it != missiles.end() && it->id == id ? &*it : nullptr; }
    HullState hull_state(entt::entity ship, const ShipType& type) const;  // which of its zones are gone, and how far its doors are open
    bool in_hangar(entt::entity ship) const { const Berth* b = reg.try_get<Berth>(ship); return b && (b->phase == BerthPhase::Coming || b->phase == BerthPhase::Inside); }  // nobody can see or hit it
    void step(Jobs& jobs);
    const std::vector<Move>& last_moves() const { return moves_; }  // of the tick that just ran
    std::pair<u32, u32> near_groups() const { return contacts_ ? std::pair(contacts_->groups, contacts_->bodies) : std::pair(0u, 0u); }
    StateHash hash() const;

    Json save() const;
    std::optional<Error> load(const Json& snapshot);  // replaces everything, or changes nothing
    std::string save_bytes() const;                   // the same, small and fast
    std::optional<Error> load_bytes(std::string_view bytes);

private:
    friend class Tx;
    friend class Battle;
    friend void run_pilots(World& world, Jobs& jobs);
    friend void run_hangars(World& world);
    friend void run_sight(World& world);
    friend void run_orders(World& world);
    void revive(u64 id);
    void erase(u64 id);
    void index(u64 id);
    void unindex(u64 id);
    void become(World& next);

    u64 next_id_ = 1, next_shot_ = 1;
    std::map<u64, entt::entity> by_id_;
    std::map<std::string, u64, std::less<>> paths_;
    std::unordered_map<u64, std::string> path_by_id_;
    mutable std::vector<std::pair<u64, entt::entity>> ordered_;
    mutable bool ordered_stale_ = true;
    const std::vector<Rig>& rigs();
    void structure_changed() { ordered_stale_ = rigs_stale_ = true; }
    std::vector<Rig> rigs_;
    bool rigs_stale_ = true;
    std::vector<Move> moves_;
    mutable NetTable net_table_;
    std::unique_ptr<Contacts> contacts_;  // holds no state between ticks
};

void run_sight(World& world);               // who sees whom, a few times a second
void run_orders(World& world);              // takes away what is done; before the pilots
// Where the ships of a group go so that none is in another's way: `at` is where they are now, `face` which way the group will look.
enum class Formation : u8 { Keep, Line, Wedge, Wall, Column };
std::vector<DVec3> formation_places(Formation how, std::span<const float> radii, std::span<const DVec3> at, DVec3 centre, DQuat face);
DVec3 place_beside(const World& world, u64 ship, u64 kept);  // where it stays while it protects another, in that one's frame
void run_squadrons(World& world);           // hands their orders to craft that have none; before the orders
u32 squadrons_in(const HangarType& hangar);
u32 squadron_size(const HangarType& hangar);
void run_pilots(World& world, Jobs& jobs);  // ships that fly themselves; before movement, once a tick
void run_hangars(World& world);             // starting, landing and making ready; at the end of the tick
// The opening of a hangar and the way out of it, in system axes; nothing if it is lost.
struct Mouth { DVec3 at, out, velocity; };
std::optional<Mouth> mouth_of(const World& world, u64 carrier, const Hangar& hangar);

// One undoable set of edits. Anything not committed is rolled back when it goes away.
struct Change {
    u64 id{};
    const ComponentDef* component{};  // null: the entity itself
    Instance before, after;           // null: not there
    bool existed{}, exists{};         // only for the entity itself
};
using Changes = std::vector<Change>;

class Tx {
public:
    explicit Tx(World& world);
    ~Tx();
    Tx(const Tx&) = delete;

    World& world;
    u64 create(std::string group, std::string id, u64 parent = 0);
    void destroy(u64 id);
    template <class T> T& edit(u64 id) { return *static_cast<T*>(edit(id, component_of<T>())); }
    void* edit(u64 id, const ComponentDef& component);
    // Something outside the entities changed too: says how to put it back and how to do it again.
    void on_undo(std::function<void(World&)> undo, std::function<void(World&)> redo);

    Json summary(size_t limit = 20);  // what changed, for people
    Changes commit();
    void rollback();

    // Puts back the before (or after) images. Refuses if someone else has changed one of the same fields since.
    static std::optional<Error> apply(World& world, const Changes& changes, bool to_before);

    std::vector<std::pair<std::function<void(World&)>, std::function<void(World&)>>> extras;

private:
    void capture_after();
    static void put(World& world, const Changes& changes, bool to_before, bool whole);
    Changes changes_;
    u64 first_next_id_;
    size_t first_event_;
    bool open_ = true;
};

}  // namespace ssg
