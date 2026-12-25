#pragma once

#include <RealityEditor/Viewport/ViewportProjection.h>

#include <imgui.h>

namespace reality::editor
{

// What an IViewportTool receives in each frame. Valid only during the call.
struct ViewportToolFrame
{
    const ViewportProjection& projection;
    ImDrawList& drawList; // Over the image, clipped to it.

    // The mouse is over the image, no gesture of the camera is in progress, Alt is not pressed, there is no dialog and no
    // earlier tool wants the mouse. A tool starts nothing without it, but goes on with what it had started.
    bool canStart = false;

    // A dialog or another application took the input: what is in progress must be cancelled.
    bool isInterrupted = false;
};

} // namespace reality::editor
