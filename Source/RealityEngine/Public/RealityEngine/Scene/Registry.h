#pragma once

#include <RealityEngine/Scene/Entity.h>

#include <entt/entity/registry.hpp>

namespace reality::engine
{

// The only header of the engine that includes EnTT, so that everyone uses the same identifier.
//
// References to components: creating components of the same type keeps them valid, and removing one of that type,
// of any entity, may move another one into its place. Do not keep them between systems; keep the Entity.
//
// Iteration follows the order of the storages, which only depends on the order of the operations: the same
// operations give the same order in every run and platform.
using Registry = entt::basic_registry<Entity>;

static_assert(entt::entt_traits<Entity>::construct(entt::entt_traits<Entity>::entity_mask,
                                                   entt::entt_traits<Entity>::version_mask)
              == kNullEntity);

} // namespace reality::engine
