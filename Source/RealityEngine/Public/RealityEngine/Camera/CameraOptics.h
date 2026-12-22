#pragma once

#include <RealityCore/Math/Glm.h>

namespace reality::engine
{

struct CameraComponent;

// What a CameraComponent means, as in Filament: filament/src/details/Camera.cpp (Apache 2.0).
//
// It clamps before computing, so the results are always finite; what is not finite counts as the minimum. The
// limits of the exposure are those of Filament.
//
// Safe from any thread.
class CameraOptics
{
public:
    static constexpr float kMinAperture = 0.5f;
    static constexpr float kMaxAperture = 64.0f;
    static constexpr float kMinShutterSpeed = 1.0f / 25000.0f;
    static constexpr float kMaxShutterSpeed = 60.0f;
    static constexpr float kMinSensitivity = 10.0f;
    static constexpr float kMaxSensitivity = 204800.0f;

    // Of this engine: Filament only requires positive values.
    static constexpr float kMinFocalLength = 1.0f; // Millimeters.
    static constexpr float kMinSensorHeight = 1.0f; // Millimeters.
    static constexpr float kMinNearPlane = 0.001f; // Meters.

    CameraOptics() = delete;

    // core::Exposure::ComputeEv100 of the clamped values.
    static float GetEv100(const CameraComponent& camera) noexcept;

    // Radians: 2 * atan(sensorHeight / (2 * focalLength)).
    static float GetVerticalFov(const CameraComponent& camera) noexcept;

    // Millimeters: the inverse, for those who think in angles. fov: radians, in (0, pi) (asserted).
    static float FocalLengthFromFov(float fov, float sensorHeight) noexcept;

    static float GetNearPlane(const CameraComponent& camera) noexcept;

    // View to clip, with reversed depth: 1 at the near plane and 0 at infinity. With f = 2 * focalLength /
    // sensorHeight, as setLensProjection of Filament:
    //
    //   x' = x * f / aspect,  y' = y * f,  z' = near,  w' = -z
    //
    // Together with a floating point depth buffer, the precision is almost the same at any distance. Whoever draws
    // with it clears the depth to 0 and compares with Greater. Clip space has +Y up: NVRHI flips the viewport.
    // Source: Reed, "Depth Precision Visualized", NVIDIA, 2015; Upchurch and Desbrun, "Tightening the Precision of
    // Perspective Rendering", 2012.
    //
    // aspect: width / height of the image, positive (asserted).
    static glm::mat4 MakeProjection(const CameraComponent& camera, float aspect) noexcept;
};

} // namespace reality::engine
