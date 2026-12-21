#pragma once

#include <cstdint>

namespace reality::core
{

// Quality presets, from the cheapest to the most expensive.
enum class ScalabilityProfile : std::uint8_t
{
    Low,
    Medium,
    High,
    Epic,
    Cinematic,
};

} // namespace reality::core
