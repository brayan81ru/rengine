#pragma once

#include <RealityEngine/Serialization/SceneEntityId.h>

namespace reality::editor
{

// The nearest thing that a ray meets. See ScenePicker.
struct PickHit
{
    engine::SceneEntityId m_entity{}; // Zero: nothing.
    double m_distance = 0.0; // Meters from the origin of the ray.
};

} // namespace reality::editor
