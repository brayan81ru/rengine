#pragma once

#include <RealityCore/Formats/AssetType.h>
#include <RealityEngine/Serialization/SceneError.h>

namespace reality::engine
{

struct SceneData;

// The rules of SceneData that can be checked without its prefabs. What is inside of the archives is not looked at.
// Stateless.
class SceneDataValidator
{
public:
    SceneDataValidator() = delete;

    // InvalidFile for the first rule that is broken. type: Scene or Prefab.
    static SceneError Check(const SceneData& data, core::AssetType type);
};

} // namespace reality::engine
