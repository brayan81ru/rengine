#pragma once

#include <cstdint>

namespace reality::rendercore
{

// GPU time of a group of passes.
struct RdgGroupTiming
{
    const char* name = ""; // Of its first pass. Static lifetime.
    std::uint32_t passCount = 0; // More than one if they were merged.
    float milliseconds = 0.0f;
};

} // namespace reality::rendercore
