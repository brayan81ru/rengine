#pragma once

#include <RealityCore/Formats/AssetId.h>

namespace reality::engine
{

// The root of an instance of a prefab. It has a PrefabMemberComponent too, as every entity of the instance.
//
// The instances inside of the prefab do not have it: they are a part of the outer one, which is the one that the scene
// knows. Written by SceneLoader and PrefabLinks. Not reflected: PrefabInstanceData has it. Threads: see World.
struct PrefabInstanceComponent
{
    core::AssetId m_prefab; // A .rprefab. Not zero.
};

} // namespace reality::engine
