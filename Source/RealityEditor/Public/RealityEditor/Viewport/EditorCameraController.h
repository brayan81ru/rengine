#pragma once

namespace reality::editor
{

class EditorCamera;
struct CameraInput;

// Moves an EditorCamera with the input of a frame.
//
// CVars, read in every Update; those that are not positive count as 0:
// - sys.Editor.Camera.Speed: meters per second. The wheel changes it while flying, in the Runtime layer, limited to
//   [0.01, 10000]. Defaults to 5.
// - sys.Editor.Camera.FastMultiplier: of the speed. Defaults to 3.5.
// - sys.Editor.Camera.LookSensitivity: degrees per unit of the mouse. Defaults to 0.12.
// - sys.Editor.Camera.OrbitSensitivity: degrees per unit of the mouse. Defaults to 0.458.
// - sys.Editor.Camera.DollySensitivity: the distance is multiplied by exp(this * mouse). Defaults to 0.012.
// - sys.Editor.Camera.ZoomSensitivity: the distance is multiplied by exp(-this * steps of the wheel). Defaults to 0.12.
//
// Stateless. Threads: the Game Thread.
class EditorCameraController
{
public:
    EditorCameraController() = delete;

    // seconds: of the frame, without the scale of the game. viewportHeight: in the unit of the mouse.
    static void Update(EditorCamera& camera, const CameraInput& input, double seconds, double viewportHeight);
};

} // namespace reality::editor
