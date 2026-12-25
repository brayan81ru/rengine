#pragma once

#include <RealityEngine/Serialization/SceneEntityId.h>

#include <cstdint>

namespace reality::editor
{

// The nearest thing that a ray meets. See ScenePicker.
struct PickHit
{
    engine::SceneEntityId m_entity{}; // Zero: nothing.
    double m_distance = 0.0; // Meters from the origin of the ray.
    std::uint32_t m_materialSlot = 0; // Of the triangle. Zero when picked by the box.
};

} // namespace reality::editor
