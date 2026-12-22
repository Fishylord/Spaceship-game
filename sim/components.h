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

struct ComponentDef {
    TypeDef type;
    const void* (*get)(const entt::registry&, entt::entity){};  // null if the entity has none
    void* (*make)(entt::registry&, entt::entity){};             // adds it, or returns the existing one
    void (*remove)(entt::registry&, entt::entity){};
};

const std::deque<ComponentDef>& components();  // in a fixed order, which hashing and snapshots rely on
const ComponentDef* find_component(std::string_view name);  // ignores case
template <class T> const ComponentDef& component_of();

}  // namespace ssg
