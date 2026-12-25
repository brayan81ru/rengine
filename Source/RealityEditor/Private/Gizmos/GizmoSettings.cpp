#include <RealityEditor/Gizmos/GizmoSettings.h>

#include <RealityCore/CVar/CVar.h>

namespace reality::editor
{
namespace
{

core::CVar<bool> CVarSnap("sys.Editor.Gizmo.Snap", false, "The gizmo snaps. Ctrl during a drag does the opposite.");
core::CVar<float> CVarTranslationSnap("sys.Editor.Gizmo.TranslationSnap", 0.5f, "Step of the move gizmo.",
                                      core::CVarFlags::None, {.m_min = 0.0, .m_unit = "m"});
core::CVar<float> CVarRotationSnap("sys.Editor.Gizmo.RotationSnap", 15.0f, "Step of the rotate gizmo, in degrees.",
                                   core::CVarFlags::None, {.m_min = 0.0, .m_max = 360.0});
core::CVar<float> CVarScaleSnap("sys.Editor.Gizmo.ScaleSnap", 0.1f, "Step of the scale gizmo.", core::CVarFlags::None,
                                {.m_min = 0.0});

} // namespace

void GizmoSettings::ReadSnap(bool isInverted)
{
    const bool isOn = CVarSnap.Get() != isInverted;
    translationSnap = isOn ? static_cast<double>(CVarTranslationSnap.Get()) : 0.0;
    rotationSnap = isOn ? static_cast<double>(CVarRotationSnap.Get()) : 0.0;
    scaleSnap = isOn ? static_cast<double>(CVarScaleSnap.Get()) : 0.0;
}

} // namespace reality::editor
