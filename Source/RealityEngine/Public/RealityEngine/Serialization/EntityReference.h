#pragma once

#include <RealityEngine/Serialization/SceneEntityId.h>

namespace reality::engine
{

// How a component refers to another entity: the only type for it, because an Entity cannot be saved. It is a reflected
// type, "EntityReference": SceneLoader finds it in any component, also inside of arrays and structs, and changes the
// ids of a prefab into those of its instance.
//
//   const Entity target = ids.Find(component.m_target.m_id); // kNullEntity if it no longer exists.
//
// Keep the result only during the frame: the entity may be destroyed, or loaded later.
struct EntityReference
{
    SceneEntityId m_id{}; // Zero: none.

    friend bool operator==(const EntityReference&, const EntityReference&) noexcept = default;
};

} // namespace reality::engine
