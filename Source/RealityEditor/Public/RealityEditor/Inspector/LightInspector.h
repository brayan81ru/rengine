#pragma once

#include <RealityEditor/Inspector/IComponentInspector.h>
#include <RealityEditor/Scene/LightPresetItem.h>

#include <span>

namespace reality::editor
{

// The section of a light: the menu "Preset", "Temperature" under the color, and the rest with PropertyTree. One object for each
// of the three types of light, registered by StandardInspectors.
//
// Preset: LightPresetList::Apply on every selected light, one step of undo.
//
// Temperature: kelvin, from ColorTemperature::kMinKelvin to kMaxKelvin. It is not stored: it writes the color of the
// component, and what it shows is ColorTemperature::EstimateKelvin of that color. A color that is not of a lamp, such as
// green, shows no number; writing one replaces it. A drag is one step of undo.
//
// Ownership: InspectorRegistry. Threads: the Game Thread, during a frame of Dear ImGui.
class LightInspector final : public IComponentInspector
{
public:
    // presets: one of the lists of LightPresetList, that of the type for which it is registered.
    explicit LightInspector(std::span<const LightPresetItem> presets) noexcept
        : m_presets(presets)
    {
    }

    void Draw(const InspectorContext& context, const PropertyHandle& component) override;

private:
    std::span<const LightPresetItem> m_presets;
};

} // namespace reality::editor
