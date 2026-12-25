#pragma once

#include <RealityEditor/Gizmos/GizmoHandle.h>

struct ImDrawList;

namespace reality::editor
{

class GizmoDrag;
class GizmoGeometry;
class ViewportProjection;

// How the gizmo looks: that of the previous editor (TransformGizmo.cpp, DrawGizmo and DrawPreview), with the colors of
// EditorPalette. Stateless. Threads: the Game Thread, during a frame of Dear ImGui.
class GizmoDrawing
{
public:
    GizmoDrawing() = delete;

    // highlighted: under the mouse, or in use.
    static void Draw(ImDrawList& drawList, const GizmoGeometry& geometry, GizmoHandle highlighted);

    // The trail from the start of the drag, and the number: meters, degrees or factor.
    static void DrawFeedback(ImDrawList& drawList, const ViewportProjection& projection, const GizmoDrag& drag);
};

} // namespace reality::editor
