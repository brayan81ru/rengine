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

    // rhi::Window::GetContentScale, to follow the scale that the system has for the display. The interface is
    // sys.ImGui.Scale * contentScale * windowSize / framebufferSize times bigger: where screen coordinates already have
    // the scale, as in macOS, it does not count twice. That product without the CVar never makes it smaller. 1: ignored.
    float contentScale = 1.0f;
};

} // namespace reality::engine
