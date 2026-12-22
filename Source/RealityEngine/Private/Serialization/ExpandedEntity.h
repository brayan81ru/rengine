#pragma once

#include <RealityCore/Formats/AssetId.h>
#include <RealityEngine/Serialization/SceneEntityId.h>
#include <RealityEngine/Transform/TransformComponent.h>

#include "Serialization/ExpandedComponent.h"

#include <cstddef>
#include <vector>

namespace reality::engine
{

// An entity of a file once the prefabs have been expanded. See SceneExpander.
struct ExpandedEntity
{
    static constexpr std::size_t kNoInstance = static_cast<std::size_t>(-1);

    SceneEntityId m_id;
    SceneEntityId m_parent; // Zero if it has none. Of an entity that comes before.
    bool m_hasTransform = false;
    TransformComponent m_transform;
    std::vector<ExpandedComponent> m_components; // Sorted by the name of their type.

    // Of the entities of an instance: the position of its root, and their id in the prefab.
    std::size_t m_instance = kNoInstance;
    SceneEntityId m_local;
    core::AssetId m_prefab; // Not zero only in the root of an instance.
};

} // namespace reality::engine
