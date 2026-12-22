#pragma once

#include <RealityEngine/Serialization/SceneEntityId.h>
#include <RealityEngine/Transform/TransformComponent.h>

#include <cstdint>

namespace reality::engine
{

// An entity in a file: an ordinary one, or the root of an instance of a prefab. See SceneData.
struct SceneEntityData
{
    static constexpr std::uint32_t kNoInstance = 0xFFFF'FFFF;

    SceneEntityId m_id; // Not zero.

    // Zero if it has none. Of an entity that comes before in SceneData::m_entities, or of one that is inside of an
    // instance that comes before, which is not in the list: see SceneEntityId::Derive. Both have a transform.
    SceneEntityId m_parent;

    bool m_hasTransform = false; // Otherwise it has no parent, and m_transform is the default one.
    TransformComponent m_transform; // The three things that it saves: local transform, mobility and layer.

    // Position in SceneData::m_instances. The entity is then the root of the prefab: it has a transform, which replaces
    // all of the one in the prefab, and its components are those of the prefab, so it is in no ComponentTableData.
    std::uint32_t m_instance = kNoInstance;
};

} // namespace reality::engine
