#pragma once

#include <RealityEngine/Light/DirectionalLightPreset.h>
#include <RealityEngine/Light/PointLightPreset.h>
#include <RealityEngine/Light/SpotLightPreset.h>

#include <variant>

namespace reality::editor
{

// A preset of engine::LightPresets as the menus show it. See LightPresetList.
struct LightPresetItem
{
    const char* m_name = ""; // "Bulb 60 W". Also the name of the entity that is created with it.
    std::variant<engine::PointLightPreset, engine::SpotLightPreset, engine::DirectionalLightPreset> m_preset{};
};

} // namespace reality::editor
