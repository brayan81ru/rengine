#pragma once

#include <RealityEngine/Scene/Entity.h>

#include <string_view>

namespace reality::sandbox
{

// A mesh of the scene that can be selected. See SceneBuilder.
struct SceneProp
{
    engine::Entity entity = engine::kNullEntity;
    std::string_view name; // The path of its mesh. Static lifetime.
};

} // namespace reality::sandbox
