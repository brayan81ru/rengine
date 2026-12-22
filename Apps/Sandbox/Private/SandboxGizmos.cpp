#include "SandboxGizmos.h"

#include <RealityCore/CVar/CVar.h>
#include <RealityCore/Curves/SplineSampler.h>
#include <RealityCore/DebugDraw/DebugShapes.h>

#include <array>
#include <utility>

namespace reality::sandbox
{

namespace
{

core::CVar<bool> CVarGizmos("sys.Sandbox.Gizmos", true, "Whether the gizmos of the demo are drawn.");

// Around the props, just above the floor.
constexpr std::array<glm::dvec3, 6> kPath = {{{-6.0, 0.05, 2.0},
                                              {-2.0, 0.05, 3.2},
                                              {2.0, 0.05, 2.0},
                                              {6.0, 0.05, 2.8},
                                              {5.5, 0.05, -3.0},
                                              {-5.5, 0.05, -3.0}}};
constexpr double kLapSeconds = 10.0;
constexpr double kPulseSeconds = 0.8;
constexpr double kMinRadius = 0.12;
constexpr double kMaxRadius = 0.3;

} // namespace

SandboxGizmos::SandboxGizmos()
{
    if (auto spline = core::Spline<glm::dvec3>::FromCatmullRom(kPath, 0.5, true))
    {
        m_path.emplace(std::move(*spline));
        m_points = core::SplineSampler<glm::dvec3>::Flatten(m_path->GetSpline(), 0.01);

        core::TweenSequence lap;
        lap.Append(kLapSeconds, core::ValueTweenDesc<double>{
                                    .m_set = [this](const double& value) { m_distance = value; },
                                    .m_from = 0.0,
                                    .m_to = m_path->GetLength()});
        m_tweens.Play(std::move(lap), {.m_loopCount = core::TweenPlayback::kInfiniteLoops});
    }
    core::TweenSequence pulse;
    pulse.Append(kPulseSeconds, core::ValueTweenDesc<double>{
                                    .m_set = [this](const double& value) { m_radius = value; },
                                    .m_from = kMinRadius,
                                    .m_to = kMaxRadius,
                                    .m_easing = core::Easing::SineInOut});
    m_tweens.Play(std::move(pulse), {.m_loopCount = core::TweenPlayback::kInfiniteLoops,
                                     .m_loopMode = core::TweenLoopMode::PingPong});
}

void SandboxGizmos::Update(float seconds, const std::optional<glm::dvec3>& selection)
{
    m_queue.Advance(seconds);
    m_tweens.Update(seconds);
    if (!CVarGizmos.Get())
    {
        return;
    }

    core::WorldTransform origin;
    origin.m_position = {0.0, 0.02, 0.0};
    core::DebugShapes::Axes(m_queue, origin, 1.5, {.m_thickness = 3.0f});

    const core::DebugStyle pathStyle{.m_color = {0.1f, 0.6f, 1.0f, 1.0f},
                                     .m_depthMode = core::DebugDepthMode::Dimmed};
    for (std::size_t i = 1; i < m_points.size(); ++i)
    {
        core::DebugShapes::Line(m_queue, m_points[i - 1], m_points[i], pathStyle);
    }
    if (m_path)
    {
        const glm::dvec3 point = m_path->EvaluateAtDistance(m_distance) + glm::dvec3(0.0, kMaxRadius, 0.0);
        core::DebugShapes::Sphere(m_queue, point, m_radius, {.m_color = {1.0f, 0.8f, 0.1f, 1.0f}});
    }
    if (selection)
    {
        const glm::dvec3 tip = *selection + glm::dvec3(0.0, 0.9, 0.0);
        core::DebugShapes::Arrow(m_queue, tip + glm::dvec3(0.0, 0.6 + m_radius, 0.0),
                                 tip + glm::dvec3(0.0, m_radius, 0.0), 0.25,
                                 {.m_color = {1.0f, 0.35f, 0.0f, 1.0f}, .m_thickness = 3.0f,
                                  .m_depthMode = core::DebugDepthMode::Always});
    }
}

} // namespace reality::sandbox
