#pragma once

#include <RealityRHI/Platform/Extent2D.h>

namespace reality::editor
{

// Chooses the size with which the scene is rendered. A new size recreates every texture of the renderer, so while the user
// drags a separator it only follows the window from time to time, and the image is stretched in between.
//
// CVar sys.Editor.Viewport.ResizeInterval, read by every Update: seconds between changes during a drag. Defaults to 0.1;
// 0 follows it in every frame.
//
// A value type. Threads: the Game Thread.
class ViewportSize
{
public:
    // wanted: pixels. Empty, such as with the window minimized: empty at once. seconds: since the last call.
    // Returns the one of this frame.
    rhi::Extent2D Update(rhi::Extent2D wanted, bool isResizing, float seconds);

    rhi::Extent2D Get() const noexcept { return m_extent; }

private:
    rhi::Extent2D m_extent;
    float m_elapsed = 0.0f; // Since the last change.
};

} // namespace reality::editor
