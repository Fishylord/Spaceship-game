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

}  // namespace ssg
