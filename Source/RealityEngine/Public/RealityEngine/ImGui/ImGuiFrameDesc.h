#pragma once

#include <RealityRHI/Platform/Extent2D.h>

namespace reality::engine
{

// See ImGuiSession::BeginFrame.
struct ImGuiFrameDesc
{
    rhi::Extent2D windowSize; // Screen coordinates, the unit of the mouse. Empty: nothing is drawn.
    rhi::Extent2D framebufferSize; // Pixels, for the density of the glyphs.
    float seconds = 0.0f; // Since the last frame, without the scale of the game. Values that are not positive count as
                          // a very small one, because Dear ImGui rejects them.
};

} // namespace reality::engine
