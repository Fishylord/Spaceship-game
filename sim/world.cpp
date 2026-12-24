#include "sim/world.h"
#include "base/bytes.h"
#include "base/files.h"

namespace ssg {
namespace {
struct StableId { u64 value; };  // kept beside the components, not one of them
constexpr int kSnapshotFormat = 1;
}  // namespace

Json StateHash::json() const {
    Json s = Json::object();
    for (const auto& [name, value] : sections) s[name] = hex(value);
    return {{"tick", tick}, {"total", hex(total)}, {"sections", s}};
}

World::World(u64 seed_) : seed(seed_) {
    for (const auto& c : components()) c.prepare(reg);  // jobs may look for a kind of component nobody has yet
}
World::~World() = default;

// ---- entities and paths

void World::revive(u64 id) {
    const auto e = reg.create();
    reg.emplace<StableId>(e, id);
    by_id_[id] = e;
    structure_changed();
}

void World::erase(u64 id) {
    const auto it = by_id_.find(id);
    if (it == by_id_.end()) return;
    unindex(id);
    reg.destroy(it->second);
    by_id_.erase(it);
    structure_changed();
}

void World::index(u64 id) {
    unindex(id);
    const Name* n = get<Name>(id);
    if (!n) return;
    const Parent* p = get<Parent>(id);
    std::string path = (p && p->owner.id ? path_of(p->owner.id) : "") + "/" + n->group + "/" + n->id;
    paths_[path] = id;
    path_by_id_[id] = std::move(path);
}

void World::unindex(u64 id) {
    const auto it = path_by_id_.find(id);
    if (it == path_by_id_.end()) return;
    paths_.erase(it->second);
    path_by_id_.erase(it);
}

u64 World::create(std::string group, std::string id, u64 parent) {
    const u64 key = next_id_++;
    revive(key);
    const auto e = find(key);
    reg.emplace<Name>(e, std::move(group), std::move(id));
    if (parent) reg.emplace<Parent>(e, EntityRef{parent});
    index(key);
    return key;
}

void World::destroy(u64 id) {
    for (const u64 c : children(id)) destroy(c);
    erase(id);
}

entt::entity World::find(u64 id) const {
    const auto it = by_id_.find(id);
    return it == by_id_.end() ? entt::entity{entt::null} : it->second;
}

std::vector<u64> World::children(u64 id) const {
    std::vector<u64> out;
    const std::string inside = path_of(id) + "/";
    for (auto it = paths_.lower_bound(inside); it != paths_.end() && it->first.starts_with(inside); ++it)
        if (const Parent* p = get<Parent>(it->second); p && p->owner.id == id) out.push_back(it->second);
    std::ranges::sort(out);
    return out;
}

const std::vector<std::pair<u64, entt::entity>>& World::ordered() const {
    if (ordered_stale_) {
        ordered_.assign(by_id_.begin(), by_id_.end());
        ordered_stale_ = false;
    }
    return ordered_;
}

std::string World::path_of(u64 id) const {
    const auto it = path_by_id_.find(id);
    return it == path_by_id_.end() ? std::format("/gone/{}", id) : it->second;
}
u64 World::id_of(std::string_view path) const {
    const auto it = paths_.find(path);
    return it == paths_.end() ? 0 : it->second;
}
std::vector<std::string> World::similar_paths(std::string_view path) const {
    std::vector<std::string> all;
    for (const auto& [p, id] : paths_) all.push_back(p);
    return closest(path, all);
}

void World::emit(std::string type, u64 subject, Json data, u64 cause) {
    events.push_back({0, tick, cause, std::move(type), subject ? path_of(subject) : "", std::move(data)});
}

// ---- one tick

const std::vector<Rig>& World::rigs() {
    if (!rigs_stale_) return rigs_;
    rigs_stale_ = false;
    rigs_.clear();
    std::unordered_map<u64, size_t> where;
    for (const auto& [id, e] : ordered()) {  // an owner always has a lower id than what belongs to it
        if (reg.all_of<Transform, RigidBody>(e)) { where[id] = rigs_.size(); rigs_.push_back({.id = id, .e = e}); }
        else if (const Parent* p = reg.try_get<Parent>(e))
            if (const auto it = where.find(p->owner.id); it != where.end()) {
                Rig& r = rigs_[it->second];
                if (reg.all_of<Engine>(e)) r.engines.push_back(e);
                else if (reg.all_of<Zone>(e)) r.zones.push_back(e);
                else if (reg.all_of<Gun>(e)) r.guns.push_back(e);
                else if (reg.all_of<Turret>(e)) r.turrets.push_back(e);
                else if (reg.all_of<Module>(e)) r.modules.push_back(e);
                else if (reg.all_of<Launcher>(e)) r.launchers.push_back(e);
                else if (reg.all_of<Hangar>(e)) r.hangars.push_back(e);
                else if (reg.all_of<TubeHatch>(e)) r.hatches.push_back(e);
            }
    }
    return rigs_;
}

void World::step(Jobs& jobs) {
    run_sight(*this);
    run_squadrons(*this);
    run_orders(*this);
    run_pilots(*this, jobs);
    const auto& all = rigs();
    moves_.assign(all.size(), {});
    auto news = jobs.collect<Event>(u32(all.size()), 16, Priority::High, [&](u32 begin, u32 end, std::vector<Event>& out) {
        for (u32 i = begin; i < end; ++i) {
            move_alone(*this, all[i], moves_[i], out);
            const Berth* berth = reg.try_get<Berth>(all[i].e);
            if (const Ship* ship = reg.try_get<Ship>(all[i].e); ship && (!berth || berth->phase == BerthPhase::Out))  // in and close to a hangar nothing bumps into anything
                if (const auto type = catalog->ships.find(ship->type); type != catalog->ships.end()) moves_[i].radius_m = type->second.radius_m;
        }
    });
    events.insert(events.end(), std::make_move_iterator(news.begin()), std::make_move_iterator(news.end()));

    if (!contacts_) contacts_ = std::make_unique<Contacts>();
    for (const Impact& hit : contacts_->resolve(moves_, *this)) {
        Json data = {{"with", path_of(hit.b)}, {"speed_mps", hit.speed_mps}, {"energy_j", hit.energy_j}};
        data["at"] = {{"right_m", hit.point.x}, {"up_m", hit.point.y}, {"fwd_m", -hit.point.z}};
        emit("collision.impact", hit.a, std::move(data));
    }

    jobs.for_chunks(u32(all.size()), 256, Priority::High, [&](u32, u32 begin, u32 end) {
        for (u32 i = begin; i < end; ++i) {
            const Move& m = moves_[i];
            Transform& t = reg.get<Transform>(m.e);
            RigidBody& b = reg.get<RigidBody>(m.e);
            t.rot = to_float(m.rot1);
            t.pos_m = m.at1 - rotate(normalized(to_double(t.rot)), m.com_m);
            b.velocity_mps = m.velocity;
            b.turn_rate_radps = to_float(rotate(conjugate(m.rot1), m.spin));
        }
    });
    Battle(*this, jobs).run();
    run_hangars(*this);
    ++tick;
}

StateHash World::hash() const {
    // The next free id is left out on purpose: undoing a spawn must give back the same state.
    StateHash h{tick, 0, {}};
    Hasher total;
    total.value(tick);
    total.value(seed);
    for (const auto& c : components()) {
        Hasher section;
        for (const auto& [id, e] : ordered())
            if (const void* p = c.get(reg, e)) {
                section.value(id);
                hash_fields(c.type, p, section);
            }
        h.sections.emplace_back(c.type.name, section.digest());
        total.value(h.sections.back().second);
    }
    {
        Hasher section;
        for (const Shot& s : shots) hash_fields(shot_type(), &s, section);
        h.sections.emplace_back("shots", section.digest());
        total.value(h.sections.back().second);
    }
    if (!missiles.empty() || air > 0) {
        Hasher section;
        section.value(air);
        for (const Missile& m : missiles) hash_fields(missile_type(), &m, section);
        h.sections.emplace_back("missiles", section.digest());
        total.value(h.sections.back().second);
    }
    if (!net.empty()) {
        Hasher section;
        for (const NetCell& t : net) hash_fields(net_cell_type(), &t, section);
        h.sections.emplace_back("net", section.digest());
        total.value(h.sections.back().second);
    }
    if (!scars.empty()) {
        Hasher section;
        for (const Scar& c : scars) hash_fields(scar_type(), &c, section);
        h.sections.emplace_back("scars", section.digest());
        total.value(h.sections.back().second);
    }
    if (!orders.empty() || !contacts.empty()) {
        Hasher section;
        for (const Order& o : orders) hash_fields(order_type(), &o, section);
        for (const Contact& c : contacts) hash_fields(contact_type(), &c, section);
        h.sections.emplace_back("command", section.digest());
        total.value(h.sections.back().second);
    }
    if (!wings.empty()) {
        Hasher section;
        for (const Wing& g : wings) hash_fields(wing_type(), &g, section);
        h.sections.emplace_back("squadrons", section.digest());
        total.value(h.sections.back().second);
    }
    h.total = total.digest();
    return h;
}

// ---- snapshots

Json World::save() const {
    Json list = Json::array();
    for (const auto& [id, e] : ordered()) {
        Json parts = Json::object();
        for (const auto& c : components())
            if (const void* p = c.get(reg, e)) parts[c.type.name] = to_json(c.type, p, this, JsonMode::Exact);
        list.push_back({{"id", id}, {"components", std::move(parts)}});
    }
    Json flying = Json::array();
    for (const Shot& s : shots) flying.push_back(to_json(shot_type(), &s, this, JsonMode::Exact));
    Json guided = Json::array();
    for (const Missile& m : missiles) guided.push_back(to_json(missile_type(), &m, this, JsonMode::Exact));
    Json torn = Json::array(), marks = Json::array();
    for (const Scar& c : scars) marks.push_back(to_json(scar_type(), &c, this, JsonMode::Exact));
    for (const NetCell& t : net) torn.push_back(to_json(net_cell_type(), &t, this, JsonMode::Exact));
    Json told = Json::array(), known = Json::array();
    for (const Order& o : orders) told.push_back(to_json(order_type(), &o, this, JsonMode::Exact));
    for (const Contact& c : contacts) known.push_back(to_json(contact_type(), &c, this, JsonMode::Exact));
    Json groups = Json::array();
    for (const Wing& g : wings) groups.push_back(to_json(wing_type(), &g, this, JsonMode::Exact));
    return {{"wings", std::move(groups)}, {"orders", std::move(told)}, {"contacts", std::move(known)}, {"format", kSnapshotFormat}, {"tick", tick}, {"seed", seed}, {"next_id", next_id_}, {"entities", std::move(list)}, {"next_shot", next_shot_}, {"shots", std::move(flying)}, {"net", std::move(torn)}, {"scars", std::move(marks)}, {"missiles", std::move(guided)}, {"air", air}};
}

std::optional<Error> World::load(const Json& s) {
    auto broken = [](std::string why) { return Error{"bad_snapshot", std::move(why), {}, {}, {}, {}}; };
    World next(1);
    try {
        if (s.at("format") != kSnapshotFormat) return broken(std::format("Snapshot format {} is not supported.", s.at("format").dump()));
        next.tick = s.at("tick");
        next.seed = s.at("seed");
        for (const auto& item : s.at("entities")) {
            const u64 id = item.at("id");
            next.revive(id);
            for (const auto& [name, value] : item.at("components").items()) {
                const ComponentDef* c = find_component(name);
                if (!c) {
                    log_warn("snapshot: component {} no longer exists and was skipped", name);
                    continue;
                }
                for (const auto& f : c->type.fields)
                    if (!value.contains(f.name) && (f.old_name.empty() || !value.contains(f.old_name)))
                        log_warn("snapshot: {}.{} is new and starts at its default", c->type.name, f.name);
                if (auto e = from_json(c->type, value, c->make(next.reg, next.find(id)), nullptr, JsonMode::Exact)) return e;
            }
        }
        next.next_id_ = s.at("next_id");
        next.next_shot_ = s.value("next_shot", u64(1));
        for (const auto& v : s.value("shots", Json::array())) if (auto e = from_json(shot_type(), v, &next.shots.emplace_back(), nullptr, JsonMode::Exact)) return e;
        for (const auto& v : s.value("missiles", Json::array())) if (auto e = from_json(missile_type(), v, &next.missiles.emplace_back(), nullptr, JsonMode::Exact)) return e;
        next.air = s.value("air", 0.f);
        for (const auto& v : s.value("orders", Json::array())) if (auto e = from_json(order_type(), v, &next.orders.emplace_back(), nullptr, JsonMode::Exact)) return e;
        for (const auto& v : s.value("wings", Json::array())) if (auto e = from_json(wing_type(), v, &next.wings.emplace_back(), nullptr, JsonMode::Exact)) return e;
        for (const auto& v : s.value("contacts", Json::array())) if (auto e = from_json(contact_type(), v, &next.contacts.emplace_back(), nullptr, JsonMode::Exact)) return e;
        for (const auto& v : s.value("net", Json::array())) if (auto e = from_json(net_cell_type(), v, &next.net.emplace_back(), nullptr, JsonMode::Exact)) return e;
        for (const auto& v : s.value("scars", Json::array())) if (auto e = from_json(scar_type(), v, &next.scars.emplace_back(), nullptr, JsonMode::Exact)) return e;
    } catch (const nlohmann::json::exception& e) {
        return broken(e.what());
    }
    become(next);
    return std::nullopt;
}

void World::become(World& next) {
    reg = std::move(next.reg);
    by_id_ = std::move(next.by_id_);
    tick = next.tick;
    seed = next.seed;
    next_id_ = next.next_id_;
    next_shot_ = next.next_shot_;
    shots = std::move(next.shots);
    missiles = std::move(next.missiles);
    air = next.air;
    net = std::move(next.net);
    net_table_.rebuild(net);
    scars = std::move(next.scars);
    orders = std::move(next.orders);
    contacts = std::move(next.contacts);
    wings = std::move(next.wings);
    flashes.clear();
    paths_.clear();
    path_by_id_.clear();
    structure_changed();
    for (const auto& [id, e] : by_id_) index(id);  // an owner always has a lower id than what belongs to it
}

// Header, ids, then per component type its field names and types, who has one, and the values field by field.
// Loading matches fields by name, so a saved battle survives a new build that adds or removes some.
constexpr u32 kSnapshotMagic = 0x53475353;  // "SSGS"

std::string World::save_bytes() const {
    ByteWriter w;
    w.value(kSnapshotMagic);
    w.value(u32(kSnapshotFormat));
    w.value(tick);
    w.value(seed);
    w.value(next_id_);
    w.value(u32(ordered().size()));
    for (const auto& [id, e] : ordered()) w.value(id);
    w.value(u32(components().size()));
    for (const auto& c : components()) {
        std::vector<std::pair<u32, const void*>> have;
        for (u32 i = 0; i < ordered().size(); ++i) if (const void* p = c.get(reg, ordered()[i].second)) have.emplace_back(i, p);
        w.text(c.type.name);
        w.value(u32(c.type.fields.size()));
        for (const auto& f : c.type.fields) { w.text(f.name); w.value(u8(f.type)); }
        w.value(u32(have.size()));
        for (const auto& [i, p] : have) w.value(i);
        ByteWriter values;
        for (const auto& f : c.type.fields) for (const auto& [i, p] : have) write_field(f, p, values);
        w.value(u64(values.data.size()));
        w.raw(values.data.data(), values.data.size());
    }
    w.value(next_shot_);
    w.value(u32(shot_type().fields.size()));
    w.value(u32(shots.size()));
    for (const auto& f : shot_type().fields) for (const Shot& s : shots) write_field(f, &s, w);
    w.value(u32(net_cell_type().fields.size()));
    w.value(u32(net.size()));
    for (const auto& f : net_cell_type().fields) for (const NetCell& t : net) write_field(f, &t, w);
    w.value(u32(scar_type().fields.size()));
    w.value(u32(scars.size()));
    for (const auto& f : scar_type().fields) for (const Scar& c : scars) write_field(f, &c, w);
    w.value(air);
    w.value(u32(missile_type().fields.size()));
    w.value(u32(missiles.size()));
    for (const auto& f : missile_type().fields) for (const Missile& m : missiles) write_field(f, &m, w);
    w.value(u32(order_type().fields.size()));
    w.value(u32(orders.size()));
    for (const auto& f : order_type().fields) for (const Order& o : orders) write_field(f, &o, w);
    w.value(u32(contact_type().fields.size()));
    w.value(u32(contacts.size()));
    for (const auto& f : contact_type().fields) for (const Contact& c : contacts) write_field(f, &c, w);
    w.value(u32(wing_type().fields.size()));
    w.value(u32(wings.size()));
    for (const auto& f : wing_type().fields) for (const Wing& g : wings) write_field(f, &g, w);
    return std::move(w.data);
}

std::optional<Error> World::load_bytes(std::string_view bytes) {
    auto broken = [](std::string why) { return Error{"bad_snapshot", std::move(why), {}, {}, {}, {}}; };
    World next(1);
    try {
        ByteReader r{bytes};
        if (r.value<u32>() != kSnapshotMagic) return broken("This is not a snapshot.");
        if (const u32 format = r.value<u32>(); format != kSnapshotFormat) return broken(std::format("Snapshot format {} is not supported.", format));
        next.tick = r.value<u64>();
        next.seed = r.value<u64>();
        next.next_id_ = r.value<u64>();
        std::vector<entt::entity> entities(r.value<u32>());
        for (auto& e : entities) { const u64 id = r.value<u64>(); next.revive(id); e = next.find(id); }
        const u32 kinds = r.value<u32>();
        for (u32 k = 0; k < kinds; ++k) {
            const std::string name = r.text();
            const ComponentDef* c = find_component(name);
            struct Saved { std::string name; FieldType type; };
            std::vector<Saved> fields(r.value<u32>());
            for (auto& f : fields) { f.name = r.text(); f.type = FieldType(r.value<u8>()); }
            std::vector<void*> have(r.value<u32>());
            for (auto& p : have) { const u32 i = r.value<u32>(); p = c ? c->make(next.reg, entities.at(i)) : nullptr; }
            // Making a component may move earlier ones, so look them up again once all are there.
            if (c) { ByteReader again = r; again.at -= have.size() * sizeof(u32); for (auto& p : have) p = c->make(next.reg, entities[again.value<u32>()]); }
            const u64 size = r.value<u64>();
            if (!c) { log_warn("snapshot: component {} no longer exists and was skipped", name); r.raw(size); continue; }
            for (const auto& f : c->type.fields)
                if (std::ranges::none_of(fields, [&](const Saved& s) { return s.name == f.name || (!f.old_name.empty() && s.name == f.old_name); })) log_warn("snapshot: {}.{} is new and starts at its default", c->type.name, f.name);
            for (const auto& s : fields) {
                const FieldDef* f = nullptr;
                for (const auto& d : c->type.fields) if ((d.name == s.name || (!d.old_name.empty() && d.old_name == s.name)) && d.type == s.type) f = &d;
                FieldDef skip;
                skip.type = s.type;
                for (void* p : have) read_field_bytes(f ? *f : skip, f ? p : nullptr, r);
                if (!f) log_warn("snapshot: {}.{} no longer exists and was skipped", name, s.name);
            }
        }
        if (r.at < r.data.size()) {  // snapshots from before there were guns end here
            next.next_shot_ = r.value<u64>();
            if (r.value<u32>() == shot_type().fields.size()) {
                next.shots.resize(r.value<u32>());
                for (const auto& f : shot_type().fields) for (Shot& s : next.shots) read_field_bytes(f, &s, r);
            } else log_warn("snapshot: shots in flight are from another version and were left out");
        }
        if (r.at < r.data.size() && r.value<u32>() == net_cell_type().fields.size()) {
            next.net.resize(r.value<u32>());
            for (const auto& f : net_cell_type().fields) for (NetCell& t : next.net) read_field_bytes(f, &t, r);
            if (r.at < r.data.size() && r.value<u32>() == scar_type().fields.size()) {
                next.scars.resize(r.value<u32>());
                for (const auto& f : scar_type().fields) for (Scar& c : next.scars) read_field_bytes(f, &c, r);
                if (r.at < r.data.size()) {
                    next.air = r.value<float>();
                    if (r.value<u32>() == missile_type().fields.size()) {
                        next.missiles.resize(r.value<u32>());
                        for (const auto& f : missile_type().fields) for (Missile& m : next.missiles) read_field_bytes(f, &m, r);
                        if (r.at < r.data.size() && r.value<u32>() == order_type().fields.size()) {
                            next.orders.resize(r.value<u32>());
                            for (const auto& f : order_type().fields) for (Order& o : next.orders) read_field_bytes(f, &o, r);
                            if (r.at < r.data.size() && r.value<u32>() == contact_type().fields.size()) {
                                next.contacts.resize(r.value<u32>());
                                for (const auto& f : contact_type().fields) for (Contact& c : next.contacts) read_field_bytes(f, &c, r);
                                if (r.at < r.data.size() && r.value<u32>() == wing_type().fields.size()) {
                                    next.wings.resize(r.value<u32>());
                                    for (const auto& f : wing_type().fields) for (Wing& g : next.wings) read_field_bytes(f, &g, r);
                                }
                            }
                        }
                    }
                }
            }
        }
    } catch (const std::exception& e) {
        return broken(e.what());
    }
    become(next);
    return std::nullopt;
}

// ---- transactions

Tx::Tx(World& w) : world(w), first_next_id_(w.next_id_), first_event_(w.events.size()) {}
Tx::~Tx() { if (open_) rollback(); }

u64 Tx::create(std::string group, std::string id, u64 parent) {
    const u64 key = world.create(std::move(group), std::move(id), parent);
    changes_.push_back({key, nullptr, {}, {}, false, true});
    changes_.push_back({key, &component_of<Name>(), {}, {}, false, false});
    if (parent) changes_.push_back({key, &component_of<Parent>(), {}, {}, false, false});
    return key;
}

void Tx::destroy(u64 id) {
    for (const u64 c : world.children(id)) destroy(c);
    for (const auto& c : components())
        if (c.get(world.reg, world.find(id))) edit(id, c);  // keeps the before image
    const auto it = std::ranges::find_if(changes_, [&](const Change& c) { return c.id == id && !c.component; });
    if (it != changes_.end()) it->exists = false;
    else changes_.push_back({id, nullptr, {}, {}, true, false});
    world.erase(id);
}

void* Tx::edit(u64 id, const ComponentDef& component) {
    const auto e = world.find(id);
    if (!component.get(world.reg, e)) world.structure_changed();
    if (std::ranges::none_of(changes_, [&](const Change& c) { return c.id == id && c.component == &component; })) {
        const void* now = component.get(world.reg, e);
        changes_.push_back({id, &component, now ? clone(component.type, now) : nullptr, {}, false, false});
    }
    return component.make(world.reg, e);
}

void Tx::on_undo(std::function<void(World&)> undo, std::function<void(World&)> redo) { extras.emplace_back(std::move(undo), std::move(redo)); }

void Tx::capture_after() {
    for (auto& c : changes_) {
        if (!c.component) continue;
        const auto e = world.find(c.id);
        const void* now = e == entt::null ? nullptr : c.component->get(world.reg, e);
        c.after = now ? clone(c.component->type, now) : nullptr;
    }
}

Json Tx::summary(size_t limit) {
    capture_after();
    Json out = Json::array();
    size_t more = 0;
    auto add = [&](Json line) { if (out.size() < limit) out.push_back(std::move(line)); else ++more; };
    for (const auto& c : changes_) {
        if (!c.component) {
            if (c.existed == c.exists) continue;
            std::string path = world.path_of(c.id);
            if (c.existed)
                for (const auto& d : changes_)
                    if (d.id == c.id && d.component == &component_of<Name>() && d.before) {
                        const auto* n = static_cast<const Name*>(d.before.get());
                        path = "/" + n->group + "/" + n->id;
                    }
            add({{"path", path}, {"change", c.exists ? "created" : "removed"}});
        } else if (c.before && c.after) {
            for (const auto& f : c.component->type.fields)
                if (!field_equal(f, c.before.get(), c.after.get()))
                    add({{"path", world.path_of(c.id)}, {"field", c.component->type.name + "." + f.name},
                         {"before", field_json(f, c.before.get(), &world, JsonMode::People)}, {"after", field_json(f, c.after.get(), &world, JsonMode::People)}});
        }
    }
    if (more) out.push_back({{"more", more}});
    return out;
}

Changes Tx::commit() {
    capture_after();
    open_ = false;
    return std::move(changes_);
}

void Tx::rollback() {
    capture_after();
    put(world, changes_, true, true);
    for (auto it = extras.rbegin(); it != extras.rend(); ++it) it->first(world);
    world.next_id_ = first_next_id_;
    world.events.resize(first_event_);
    open_ = false;
}

void Tx::put(World& w, const Changes& changes, bool to_before, bool whole) {
    w.structure_changed();
    for (const auto& c : changes)
        if (!c.component && (to_before ? c.existed : c.exists) && w.find(c.id) == entt::null) w.revive(c.id);
    for (const auto& c : changes) {
        if (!c.component) continue;
        const auto e = w.find(c.id);
        if (e == entt::null) continue;
        const Instance& target = to_before ? c.before : c.after;
        const Instance& other = to_before ? c.after : c.before;
        if (!target) {
            c.component->remove(w.reg, e);
            continue;
        }
        const bool fresh = !c.component->get(w.reg, e);
        void* now = c.component->make(w.reg, e);
        if (whole || fresh || !other) c.component->type.copy(now, target.get());
        else
            for (const auto& f : c.component->type.fields)
                if (!field_equal(f, target.get(), other.get())) copy_field(f, now, target.get());
    }
    for (const auto& c : changes)
        if (!c.component && !(to_before ? c.existed : c.exists)) w.erase(c.id);
    std::set<u64> here;  // in order of id, so that an owner has its path before what belongs to it
    for (const auto& c : changes) if (!c.component && w.find(c.id) != entt::null) here.insert(c.id);
    for (const u64 id : here) w.index(id);
}

std::optional<Error> Tx::apply(World& w, const Changes& changes, bool to_before) {
    auto conflict = [&](const Change& c, std::string what, Json expected, Json actual) {
        Error e{"conflict", std::format("{} has changed since, so this step cannot be {}. Rewind instead.", what, to_before ? "undone" : "redone"), {}, {}, {}, {}};
        e.detail = {{"path", w.path_of(c.id)}, {"expected", std::move(expected)}, {"current", std::move(actual)}};
        return e;
    };
    for (const auto& c : changes) {
        const bool here = w.find(c.id) != entt::null;
        if (!c.component) {
            if (here != (to_before ? c.exists : c.existed)) return conflict(c, w.path_of(c.id), !here, here);
            continue;
        }
        const Instance& expected = to_before ? c.after : c.before;
        const Instance& target = to_before ? c.before : c.after;
        if (!here || !expected || !target) continue;
        const void* now = c.component->get(w.reg, w.find(c.id));
        if (!now) return conflict(c, w.path_of(c.id) + " " + c.component->type.name, true, false);
        for (const auto& f : c.component->type.fields)
            if (!field_equal(f, target.get(), expected.get()) && !field_equal(f, now, expected.get()))
                return conflict(c, w.path_of(c.id) + " " + f.name, field_json(f, expected.get(), &w, JsonMode::People), field_json(f, now, &w, JsonMode::People));
    }
    put(w, changes, to_before, false);
    return std::nullopt;
}

}  // namespace ssg
