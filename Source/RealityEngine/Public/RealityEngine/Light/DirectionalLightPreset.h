#pragma once

#include <cstdint>

namespace reality::engine
{

// Calibrated directional lights. See LightPresets.
enum class DirectionalLightPreset : std::uint8_t
{
    Sun,  // At noon.
    Moon, // Full.
};

} // namespace reality::engine
