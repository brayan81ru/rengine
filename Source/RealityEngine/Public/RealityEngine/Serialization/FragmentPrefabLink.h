#pragma once

#include <RealityCore/Formats/AssetId.h>
#include <RealityEngine/Serialization/PrefabOverrideData.h>
#include <RealityEngine/Serialization/SceneEntityId.h>

#include <vector>

namespace reality::engine
{

// That an entity of a fragment comes from a prefab: its PrefabMemberComponent and, in a root, its PrefabInstanceComponent.
struct FragmentPrefabLink
{
    SceneEntityId m_entity;
    SceneEntityId m_instance; // The root. It may be out of the fragment.
    SceneEntityId m_local;
    core::AssetId m_prefab; // Zero unless the entity is the root.
    std::vector<PrefabOverrideData> m_unknownOverrides; // UnknownDataComponent::m_overrides.
};

} // namespace reality::engine
