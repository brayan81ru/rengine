#pragma once

#include <cstdint>

namespace reality::engine
{

// Calibrated spot lights. See LightPresets.
enum class SpotLightPreset : std::uint8_t
{
    Flashlight,
    Downlight, // Recessed in a ceiling.
    StreetLamp,
    CarHeadlight, // One low beam.
};

} // namespace reality::engine
