#pragma once

#include <cstdint>

namespace reality::rhi
{

enum class GpuType : std::uint8_t
{
    Discrete,
    Integrated,
    Virtual,
    // Software implementation of Vulkan, such as lavapipe.
    Cpu,
    Other,
};

} // namespace reality::rhi
