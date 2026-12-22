#pragma once

#include <RealityCore/Formats/AssetId.h>
#include <RealityEngine/Serialization/SceneEntityId.h>
#include <RealityEngine/Serialization/SceneResult.h>

#include <string>

namespace reality::engine
{

// What failed with a scene, and where. Whoever returns it does not log it.
struct SceneError
{
    SceneResult m_result = SceneResult::Success;
    SceneEntityId m_entity{}; // Zero if it is not about one.
    core::AssetId m_prefab{}; // Zero if it is not about one.
    std::string m_component{}; // Empty if it is not about one.

    bool IsSuccess() const noexcept { return m_result == SceneResult::Success; }
};

} // namespace reality::engine
