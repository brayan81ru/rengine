#pragma once

#include <RealityCore/Math/Glm.h>
#include <RealityEngine/Camera/CameraComponent.h>
#include <RealityRHI/Platform/Extent2D.h>

namespace reality::renderer
{
struct CameraProxy;
}

namespace reality::editor
{

// The camera with which the scene is edited. It is not an entity: it is neither saved nor seen in the hierarchy, and does
// not mark the scene as modified.
//
//   extractor.Extract(world, engine::kNullEntity, extent, proxy.scene); // Leaves the proxy without camera.
//   if (!extent.IsEmpty()) { proxy.scene.camera = camera.MakeProxy(extent); }
//
// It always looks at its pivot, GetDistance() in front of it, which orbiting, panning and zooming use. Without roll. With
// yaw and pitch 0 it looks along -Z; a positive yaw turns to the right (+X) and a positive pitch, up. In double, so it is
// also precise 100 km away from the origin.
//
// The gestures are those of the previous editor. Pure math: neither input nor CVars, see EditorCameraController.
//
// A value type. Threads: the Game Thread.
class EditorCamera
{
public:
    static constexpr double kMaxPitch = 89.0; // Degrees.
    static constexpr double kMinDistance = 0.01; // Meters.
    static constexpr double kMaxDistance = 1.0e6;

    void SetPose(const glm::dvec3& position, double yaw, double pitch) noexcept; // Degrees. The distance is kept.

    // Looks at pivot from the same side, that far from it.
    void Focus(const glm::dvec3& pivot, double distance) noexcept;

    // Turns in place: the pivot moves. Degrees.
    void Look(double yaw, double pitch) noexcept;

    // Turns around the pivot. Degrees, with the same signs as Look.
    void Orbit(double yaw, double pitch) noexcept;

    // Moves the camera and the pivot. offset: meters, in world space.
    void Move(const glm::dvec3& offset) noexcept;

    // The pivot follows the mouse. delta: of the mouse, +Y down, in the unit of viewportHeight.
    void Pan(const glm::dvec2& delta, double viewportHeight) noexcept;

    // Multiplies the distance to the pivot, which does not move. factor: positive (asserted).
    void Zoom(double factor) noexcept;

    const glm::dvec3& GetPosition() const noexcept { return m_position; }
    glm::dvec3 GetPivot() const noexcept;
    double GetDistance() const noexcept { return m_distance; }
    double GetYaw() const noexcept { return m_yaw; }
    double GetPitch() const noexcept { return m_pitch; }
    glm::dquat GetRotation() const noexcept;
    glm::dvec3 GetForward() const noexcept;
    glm::dvec3 GetRight() const noexcept;
    glm::dvec3 GetUp() const noexcept;

    // Exposure, lens and near plane. SceneSession::GetViewOptics gives those with which the scene is meant to be seen.
    void SetOptics(const engine::CameraComponent& optics) noexcept { m_optics = optics; }
    const engine::CameraComponent& GetOptics() const noexcept { return m_optics; }

    // With engine::CameraOptics, as SceneExtractor does for the camera of an entity. extent: pixels, not empty (asserted).
    renderer::CameraProxy MakeProxy(rhi::Extent2D extent) const noexcept;

private:
    glm::dvec3 m_position{4.0, 3.0, 8.0};
    double m_yaw = -26.565; // Towards the origin.
    double m_pitch = -18.549;
    double m_distance = 9.434;
    engine::CameraComponent m_optics;
};

} // namespace reality::editor
