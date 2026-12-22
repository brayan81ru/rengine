#pragma once

#include <cstdint>

namespace reality::renderer
{

// The two passes of the occlusion culling, or none.
//
// The first one tests everything against the depth of the previous frame. What passes is drawn, and gives the depth of
// this frame, against which the second one tests again what the first one had rejected. So an object that appears is
// drawn in the same frame, and the previous depth can only cost time, never a wrong image.
//
// Sources: Haar and Aaltonen, "GPU-Driven Rendering Pipelines", SIGGRAPH 2015; Karis, Stubbe and Wihlidal, "A Deep Dive
// into Nanite Virtualized Geometry", SIGGRAPH 2021.
enum class CullingPhase : std::uint8_t
{
    Single, // Without occlusion.
    First,
    Second,
};

} // namespace reality::renderer
