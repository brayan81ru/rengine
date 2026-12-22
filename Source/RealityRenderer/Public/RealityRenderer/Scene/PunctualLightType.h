#pragma once

#include <cstdint>

namespace reality::renderer
{

// See PunctualLightProxy.
enum class PunctualLightType : std::uint8_t
{
    Point, // The same in all directions.
    Spot,  // A cone.
};

} // namespace reality::renderer
