#pragma once

#include "GpuBlock.h"

#include <array>

namespace reality::sandbox
{

// What a frame of the benchmark took, in milliseconds.
struct FrameSample
{
    std::array<float, kGpuBlockCount> blocks{};
    float shadowMask = 0.0f; // The part of SunShadows that is not drawing its maps.
    float frame = 0.0f; // From the end of the previous one to the end of this one, on the Render Thread.
    float gameThread = 0.0f; // Without its wait for the Render Thread.
    float renderThread = 0.0f; // Without its waits for the GPU and for the window.
    bool hasGpu = false; // The GPU gave its times.
};

} // namespace reality::sandbox
