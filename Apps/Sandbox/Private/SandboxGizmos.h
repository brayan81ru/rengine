#pragma once

#include <RealityCore/Curves/ArcLengthSpline.h>
#include <RealityCore/DebugDraw/DebugDrawQueue.h>
#include <RealityCore/Math/Glm.h>
#include <RealityCore/Tween/TweenPlayer.h>

#include <optional>
#include <vector>

namespace reality::sandbox
{

// What shows the debug draw, the curves and the tweens: the axes of the world, a closed Catmull-Rom spline on the
// floor, a sphere that goes along it at constant speed and pulses, and an arrow over the selected object.
//
// CVar sys.Sandbox.Gizmos, read by every Update: whether they are drawn.
//
// Threads: the Game Thread.
class SandboxGizmos
{
public:
    SandboxGizmos();

    SandboxGizmos(const SandboxGizmos&) = delete;
    SandboxGizmos& operator=(const SandboxGizmos&) = delete;

    // Once per frame: advances the tweens and draws. selection: the position of the selected object.
    void Update(float seconds, const std::optional<glm::dvec3>& selection);

    // Adds what was drawn in this frame.
    void CopyTo(core::DebugDrawData& data) const { m_queue.CopyTo(data); }

private:
    core::DebugDrawQueue m_queue;
    std::optional<core::ArcLengthSpline<glm::dvec3>> m_path;
    std::vector<glm::dvec3> m_points; // The path, flattened.
    double m_distance = 0.0; // Along the path, set by a tween.
    double m_radius = 0.0;
    // After what its tweens write.
    core::TweenPlayer m_tweens;
};

} // namespace reality::sandbox
