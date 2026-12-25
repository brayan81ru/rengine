#include <RealityEditor/Scene/LightPresetList.h>

#include <RealityCore/Assert/Assert.h>
#include <RealityEngine/Light/LightPresets.h>

#include <array>

namespace reality::editor
{
namespace
{

const std::array kPoint{
    LightPresetItem{"Candle", engine::PointLightPreset::Candle},
    LightPresetItem{"Bulb 40 W", engine::PointLightPreset::Bulb40W},
    LightPresetItem{"Bulb 60 W", engine::PointLightPreset::Bulb60W},
    LightPresetItem{"Bulb 100 W", engine::PointLightPreset::Bulb100W},
};

const std::array kSpot{
    LightPresetItem{"Flashlight", engine::SpotLightPreset::Flashlight},
    LightPresetItem{"Downlight", engine::SpotLightPreset::Downlight},
    LightPresetItem{"Street Lamp", engine::SpotLightPreset::StreetLamp},
    LightPresetItem{"Car Headlight", engine::SpotLightPreset::CarHeadlight},
};

const std::array kDirectional{
    LightPresetItem{"Sun", engine::DirectionalLightPreset::Sun},
    LightPresetItem{"Moon", engine::DirectionalLightPreset::Moon},
};

} // namespace

std::span<const LightPresetItem> LightPresetList::GetPoint() noexcept
{
    return kPoint;
}

std::span<const LightPresetItem> LightPresetList::GetSpot() noexcept
{
    return kSpot;
}

std::span<const LightPresetItem> LightPresetList::GetDirectional() noexcept
{
    return kDirectional;
}

void LightPresetList::Apply(const LightPresetItem& item, engine::PointLightComponent& light) noexcept
{
    const auto* const preset = std::get_if<engine::PointLightPreset>(&item.m_preset);
    REALITY_ASSERT(preset != nullptr);
    const engine::PointLightComponent made = engine::LightPresets::Make(*preset);
    light.m_color = made.m_color;
    light.m_intensity = made.m_intensity;
    light.m_unit = made.m_unit;
    light.m_range = made.m_range;
    light.m_sourceRadius = made.m_sourceRadius;
}

void LightPresetList::Apply(const LightPresetItem& item, engine::SpotLightComponent& light) noexcept
{
    const auto* const preset = std::get_if<engine::SpotLightPreset>(&item.m_preset);
    REALITY_ASSERT(preset != nullptr);
    const engine::SpotLightComponent made = engine::LightPresets::Make(*preset);
    light.m_color = made.m_color;
    light.m_intensity = made.m_intensity;
    light.m_unit = made.m_unit;
    light.m_range = made.m_range;
    light.m_sourceRadius = made.m_sourceRadius;
    light.m_innerAngle = made.m_innerAngle;
    light.m_outerAngle = made.m_outerAngle;
    light.m_isFocused = made.m_isFocused;
}

void LightPresetList::Apply(const LightPresetItem& item, engine::DirectionalLightComponent& light) noexcept
{
    const auto* const preset = std::get_if<engine::DirectionalLightPreset>(&item.m_preset);
    REALITY_ASSERT(preset != nullptr);
    const engine::DirectionalLightComponent made = engine::LightPresets::Make(*preset);
    light.m_color = made.m_color;
    light.m_illuminance = made.m_illuminance;
    light.m_angularRadius = made.m_angularRadius;
}

} // namespace reality::editor
