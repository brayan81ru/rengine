#pragma once

#include <RealityEngine/Light/DirectionalLightComponent.h>
#include <RealityEngine/Light/DirectionalLightPreset.h>
#include <RealityEngine/Light/PointLightComponent.h>
#include <RealityEngine/Light/PointLightPreset.h>
#include <RealityEngine/Light/SpotLightComponent.h>
#include <RealityEngine/Light/SpotLightPreset.h>

namespace reality::engine
{

// Components with the values of real lamps: a starting point, to be changed freely.
//
// Sources. Sun 100 000 lux and full Moon 1 lux: "Physically Based Rendering in Filament", 5.1. Lumens of the bulbs:
// equivalences of the Lighting Facts label of the US FTC (40, 60 and 100 W: 450, 800 and 1600 lm). Candle: 1 candela.
// The other lamps: typical values of commercial products. Colors: the color temperature of each lamp, with
// core::ColorTemperature. Source radius: half of the size of what emits.
//
// Safe from any thread.
class LightPresets
{
public:
    LightPresets() = delete;

    static PointLightComponent Make(PointLightPreset preset) noexcept;
    static SpotLightComponent Make(SpotLightPreset preset) noexcept;
    static DirectionalLightComponent Make(DirectionalLightPreset preset) noexcept;
};

} // namespace reality::engine
