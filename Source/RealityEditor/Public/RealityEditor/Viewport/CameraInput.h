#pragma once

#include <RealityCore/Math/Glm.h>
#include <RealityEditor/Viewport/CameraGesture.h>

namespace reality::editor
{

// What a frame asks of the camera. ViewportInput makes it, and EditorCameraController uses it. Tests write it by hand.
struct CameraInput
{
    CameraGesture gesture = CameraGesture::None;
    glm::dvec2 mouseDelta{0.0}; // Screen coordinates, +Y down. Of this frame.
    glm::dvec3 move{0.0}; // Only with Fly: right, up of the world, forward; each one in [-1, 1].
    bool isFast = false; // Left Shift.
    double wheel = 0.0; // Steps, + away from the user. With Fly it changes the speed; otherwise it zooms.
};

} // namespace reality::editor
