#pragma once

#include <RealityEditor/Scene/LightPresetItem.h>

#include <span>

namespace reality::engine
{
struct DirectionalLightComponent;
struct PointLightComponent;
struct SpotLightComponent;
}

namespace reality::editor
{

// The presets of engine::LightPresets with their names, for the inspector and the menu "Create". The values are always those
// of LightPresets: here there is none.
//
// Stateless. Threads: any.
class LightPresetList
{
public:
    LightPresetList() = delete;

    // In the order of the enums. A test checks that none is missing.
    static std::span<const LightPresetItem> GetPoint() noexcept;
    static std::span<const LightPresetItem> GetSpot() noexcept;
    static std::span<const LightPresetItem> GetDirectional() noexcept;

    // What makes the lamp: color, intensity with its unit, range, source radius and angles. What belongs to the scene stays:
    // the shadows and the distances to the camera. item: of the list of that type (asserted).
    static void Apply(const LightPresetItem& item, engine::PointLightComponent& light) noexcept;
    static void Apply(const LightPresetItem& item, engine::SpotLightComponent& light) noexcept;
    static void Apply(const LightPresetItem& item, engine::DirectionalLightComponent& light) noexcept;
};

} // namespace reality::editor
