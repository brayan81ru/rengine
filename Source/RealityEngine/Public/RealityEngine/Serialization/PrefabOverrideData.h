#pragma once

#include <RealityEngine/Serialization/PrefabOverrideKind.h>
#include <RealityEngine/Serialization/SceneEntityId.h>

#include <cstdint>
#include <string>
#include <vector>

namespace reality::engine
{

// A difference between an instance and its prefab. See PrefabInstanceData.
//
// Everything that is not here follows the prefab when it changes. If what it names is no longer in the prefab, or is a
// property that a component no longer has, it is skipped with a warning, and lost the next time that the scene is saved.
// The overrides of a component that is not registered are not applied, but kept: see UnknownDataComponent.
struct PrefabOverrideData
{
    PrefabOverrideKind m_kind = PrefabOverrideKind::SetProperty;
    SceneEntityId m_entity; // Its id in the prefab, as PrefabMemberComponent::m_local.
    std::string m_component; // ComponentType::m_name, or "TransformComponent". Empty for RemoveEntity.

    // SetProperty: a core::PropertyPath, the shortest one to a value that is not a struct: "Local.Position". An array
    // is one value.
    std::string m_property;

    // SetProperty: archive of the value. AddComponent: archive of the component. The ids of its EntityReferences are
    // those of the file that has the override, not those of the prefab.
    std::vector<std::uint8_t> m_value;
};

} // namespace reality::engine
