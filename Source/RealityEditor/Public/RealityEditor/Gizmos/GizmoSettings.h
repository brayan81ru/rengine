#pragma once

#include <RealityEditor/Gizmos/GizmoPivot.h>
#include <RealityEditor/Gizmos/GizmoSpace.h>
#include <RealityEditor/Gizmos/GizmoTool.h>

namespace reality::editor
{

// How the gizmo works. The tool, the space and the pivot are of the session; the snapping, CVars:
// - sys.Editor.Gizmo.Snap: defaults to false. Ctrl during a drag does the opposite.
// - sys.Editor.Gizmo.TranslationSnap: meters. Defaults to 0.5.
// - sys.Editor.Gizmo.RotationSnap: degrees. Defaults to 15.
// - sys.Editor.Gizmo.ScaleSnap: defaults to 0.1.
// A step that is not positive is no snapping.
//
// A value type.
struct GizmoSettings
{
    GizmoTool tool = GizmoTool::Select;
    GizmoSpace space = GizmoSpace::World;
    GizmoPivot pivot = GizmoPivot::Center;
    double translationSnap = 0.0; // 0: none.
    double rotationSnap = 0.0; // Degrees.
    double scaleSnap = 0.0;

    // Fills the snapping with the CVars. isInverted: Ctrl.
    void ReadSnap(bool isInverted);
};

} // namespace reality::editor
