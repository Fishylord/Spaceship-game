#include "sim/world.h"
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

World::World(u64 seed_) : seed(seed_) {}

// ---- entities and paths

void World::revive(u64 id) {
    const auto e = reg.create();
    reg.emplace<StableId>(e, id);
    by_id_[id] = e;
    ordered_stale_ = true;
}

void World::erase(u64 id) {
    const auto it = by_id_.find(id);
    if (it == by_id_.end()) return;
    unindex(id);
    reg.destroy(it->second);
    by_id_.erase(it);
    ordered_stale_ = true;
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
    for (const auto& [key, e] : by_id_)
        if (const Parent* p = reg.try_get<Parent>(e); p && p->owner.id == id) out.push_back(key);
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

void World::step(Jobs& jobs) {
    // M0 has only drifting objects. Forces, engines and contacts arrive in M1 between these lines.
    const auto& all = ordered();
    auto moving = reg.view<Transform, const RigidBody>();
    jobs.for_chunks(u32(all.size()), 256, Priority::High, [&](u32, u32 begin, u32 end) {
        for (u32 i = begin; i < end; ++i) {
            const auto e = all[i].second;
            if (!moving.contains(e)) continue;
            auto [t, b] = moving.get<Transform, const RigidBody>(e);
            t.pos_m = t.pos_m + b.velocity_mps * kTickSeconds;
            const float rate = length(b.turn_rate_radps);
            if (rate > 0) t.rot = normalized(t.rot * axis_angle(b.turn_rate_radps * (1.0f / rate), rate * float(kTickSeconds)));
        }
    });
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
    return {{"format", kSnapshotFormat}, {"tick", tick}, {"seed", seed}, {"next_id", next_id_}, {"entities", std::move(list)}};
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
    } catch (const nlohmann::json::exception& e) {
        return broken(e.what());
    }
    reg = std::move(next.reg);
    by_id_ = std::move(next.by_id_);
    tick = next.tick;
    seed = next.seed;
    next_id_ = next.next_id_;
    paths_.clear();
    path_by_id_.clear();
    ordered_stale_ = true;
    for (const auto& [id, e] : by_id_) index(id);  // an owner always has a lower id than what belongs to it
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
    for (const auto& c : changes)  // owners first, as in the list
        if (!c.component && w.find(c.id) != entt::null) w.index(c.id);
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
