#include <RealityEditor/Viewport/EditorCameraController.h>

#include <RealityCore/CVar/CVar.h>
#include <RealityEditor/Viewport/CameraInput.h>
#include <RealityEditor/Viewport/EditorCamera.h>

#include <algorithm>
#include <cmath>

namespace reality::editor
{
namespace
{

core::CVar<float> CVarSpeed("sys.Editor.Camera.Speed", 5.0f, "Speed of the camera of the editor, m/s.");
core::CVar<float> CVarFast("sys.Editor.Camera.FastMultiplier", 3.5f, "Speed with Shift, as a multiple.");
core::CVar<float> CVarLook("sys.Editor.Camera.LookSensitivity", 0.12f, "Degrees per unit of the mouse when flying.");
core::CVar<float> CVarOrbit("sys.Editor.Camera.OrbitSensitivity", 0.458f,
                            "Degrees per unit of the mouse when orbiting.");
core::CVar<float> CVarDolly("sys.Editor.Camera.DollySensitivity", 0.012f, "Zoom per unit of the mouse.");
core::CVar<float> CVarZoom("sys.Editor.Camera.ZoomSensitivity", 0.12f, "Zoom per step of the wheel.");

constexpr float kMinSpeed = 0.01f;
constexpr float kMaxSpeed = 10000.0f;

double Positive(const core::CVar<float>& cvar) noexcept
{
    const float value = cvar.Get();
    return value > 0.0f ? static_cast<double>(value) : 0.0;
}

} // namespace

void EditorCameraController::Update(EditorCamera& camera, const CameraInput& input, double seconds,
                                    double viewportHeight)
{
    const glm::dvec2 mouse = input.mouseDelta;
    switch (input.gesture)
    {
    case CameraGesture::Fly:
    {
        const double look = Positive(CVarLook);
        camera.Look(mouse.x * look, -mouse.y * look);
        if (input.wheel != 0.0 && CVarSpeed.Get() > 0.0f)
        {
            const double factor = std::exp(Positive(CVarZoom) * input.wheel);
            CVarSpeed.Set(std::clamp(static_cast<float>(static_cast<double>(CVarSpeed.Get()) * factor), kMinSpeed,
                                     kMaxSpeed));
        }
        glm::dvec3 direction = camera.GetRight() * input.move.x + glm::dvec3(0.0, input.move.y, 0.0)
            + camera.GetForward() * input.move.z;
        const double length = glm::length(direction);
        if (length > 1.0)
        {
            direction /= length;
        }
        const double speed = Positive(CVarSpeed) * (input.isFast ? Positive(CVarFast) : 1.0);
        camera.Move(direction * speed * std::max(seconds, 0.0));
        return;
    }
    case CameraGesture::Orbit:
    {
        const double orbit = Positive(CVarOrbit);
        camera.Orbit(mouse.x * orbit, -mouse.y * orbit);
        break;
    }
    case CameraGesture::Pan:
        camera.Pan(mouse, viewportHeight);
        break;
    case CameraGesture::Dolly:
        camera.Zoom(std::exp(Positive(CVarDolly) * (mouse.y - mouse.x)));
        break;
    case CameraGesture::None:
        break;
    }
    if (input.wheel != 0.0)
    {
        camera.Zoom(std::exp(-Positive(CVarZoom) * input.wheel));
    }
}

} // namespace reality::editor
