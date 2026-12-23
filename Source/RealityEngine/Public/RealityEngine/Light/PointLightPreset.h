#pragma once

#include <cstdint>

namespace reality::engine
{

// Calibrated point lights. See LightPresets.
enum class PointLightPreset : std::uint8_t
{
    Candle,
    Bulb40W, // The incandescent bulb that it replaces gives the name, not the power.
    Bulb60W,
    Bulb100W,
};

} // namespace reality::engine
