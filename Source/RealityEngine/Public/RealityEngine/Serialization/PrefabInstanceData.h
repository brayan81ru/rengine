#pragma once

#include <RealityCore/Formats/AssetId.h>
#include <RealityEngine/Serialization/PrefabOverrideData.h>

#include <vector>

namespace reality::engine
{

// An instance of a prefab in a file. Its place in the scene is the SceneEntityData that has its position. See SceneData.
struct PrefabInstanceData
{
    core::AssetId m_prefab; // A .rprefab. Not zero.

    // In the order of the entities in the prefab, then by kind, component and property. Those of the transform of the
    // root do not exist: SceneEntityData has it whole.
    std::vector<PrefabOverrideData> m_overrides;
};

} // namespace reality::engine
