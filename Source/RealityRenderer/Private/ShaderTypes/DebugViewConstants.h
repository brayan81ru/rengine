#pragma once

#include <cstdint>

namespace reality::renderer
{

// DebugViewConstants of Shaders/GBuffer/DebugView.hlsl, push constants. See ViewConstants.
struct DebugViewConstants
{
    std::uint32_t view = 0; // SceneDebugView.
    std::uint32_t isOutputSrgb = 1; // The hardware encodes what the shader writes.
};

} // namespace reality::renderer
