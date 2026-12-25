#include <RealityEditor/Gizmos/GizmoDrag.h>

#include <RealityCore/Assert/Assert.h>
#include <RealityEditor/Gizmos/GizmoMath.h>
#include <RealityEditor/Viewport/ViewportProjection.h>

#include <algorithm>
#include <cmath>
#include <limits>

namespace reality::editor
{
namespace
{

// Of the previous editor (TransformGizmoInteraction.cpp), in units of the screen.
constexpr double kAxisPixels = 122.0;
constexpr float kUniformRadius = 64.0f;
constexpr float kScaleDeadzone = 2.0f;
constexpr double kMinimumFactor = 0.02;
constexpr double kMaximumFactor = 100.0;

constexpr double kNoPoint = std::numeric_limits<double>::quiet_NaN();

// The point of the handle under the mouse, or nothing.
std::optional<glm::dvec3> FindPoint(const ViewportProjection& projection, const GizmoFrame& frame, GizmoHandle handle,
                                    GizmoTool tool, const glm::dvec3& viewAxis, const ImVec2& mouse) noexcept
{
    const ViewportRay ray = projection.GetRay(mouse);
    const bool isAxis = handle.m_kind == GizmoHandle::Kind::Axis;
    if (isAxis && tool == GizmoTool::Translate)
    {
        const glm::dvec3& axis = frame.m_axes[handle.m_axis];
        const std::optional<double> along = GizmoMath::ProjectOnAxis(ray, frame.m_origin, axis);
        return along ? std::optional(frame.m_origin + axis * *along) : std::nullopt;
    }
    const bool hasOwnNormal = isAxis || handle.m_kind == GizmoHandle::Kind::Plane;
    return GizmoMath::HitPlane(ray, frame.m_origin, hasOwnNormal ? frame.m_axes[handle.m_axis] : viewAxis);
}

} // namespace

GizmoDrag::GizmoDrag(const ViewportProjection& projection, const GizmoFrame& frame, GizmoHandle handle, GizmoTool tool,
                     const ImVec2& mouse) noexcept
    : m_frame(frame)
    , m_handle(handle)
    , m_tool(tool)
    , m_startMouse(mouse)
    , m_viewAxis(-projection.GetForward())
{
    REALITY_ASSERT(handle);
    if (tool == GizmoTool::Scale)
    {
        m_delta.m_scaleAxes = frame.m_axes;
        m_delta.m_isWorldScale = frame.m_isWorld;
    }
    m_startPoint = FindPoint(projection, frame, handle, tool, m_viewAxis, mouse).value_or(glm::dvec3(kNoPoint));
    m_delta.m_axis = handle.m_kind == GizmoHandle::Kind::Axis ? frame.m_axes[handle.m_axis] : m_viewAxis;
}

const GizmoDelta& GizmoDrag::Update(const ViewportProjection& projection, const GizmoSettings& settings,
                                    const ImVec2& mouse) noexcept
{
    using Kind = GizmoHandle::Kind;
    if (m_tool == GizmoTool::Scale)
    {
        double factor = 1.0;
        const ImVec2 total(mouse.x - m_startMouse.x, mouse.y - m_startMouse.y);
        const std::optional<ImVec2> origin = projection.ToScreen(m_frame.m_origin);
        if (m_handle.m_kind == Kind::Axis)
        {
            const std::optional<ImVec2> end = projection.ToScreen(
                m_frame.m_origin + m_frame.m_axes[m_handle.m_axis] * (projection.GetUnitSize(m_frame.m_origin) * kAxisPixels));
            if (origin && end)
            {
                const float x = end->x - origin->x;
                const float y = end->y - origin->y;
                const float length = std::max(std::hypot(x, y), 1.0f);
                factor += static_cast<double>((total.x * x + total.y * y) / (length * length));
            }
        }
        else if (origin && m_handle.m_kind == Kind::Plane)
        {
            // By how much farther from the origin, or nearer.
            const float start = std::hypot(m_startMouse.x - origin->x, m_startMouse.y - origin->y);
            const float away = std::hypot(mouse.x - origin->x, mouse.y - origin->y) - start;
            if (std::abs(away) > kScaleDeadzone)
            {
                factor += static_cast<double>(away / std::max(start, kUniformRadius));
            }
        }
        else if (origin && std::abs(total.x) > kScaleDeadzone)
        {
            const float radius =
                std::max(std::hypot(m_startMouse.x - origin->x, m_startMouse.y - origin->y), kUniformRadius);
            factor += static_cast<double>(total.x / radius);
        }
        factor = std::clamp(factor, kMinimumFactor, kMaximumFactor);
        m_delta.m_scale = glm::dvec3(factor);
        if (m_handle.m_kind == Kind::Axis)
        {
            m_delta.m_scale = glm::dvec3(1.0);
            m_delta.m_scale[m_handle.m_axis] = factor;
        }
        else if (m_handle.m_kind == Kind::Plane)
        {
            m_delta.m_scale[m_handle.m_axis] = 1.0;
        }
        return m_delta;
    }

    const std::optional<glm::dvec3> point = FindPoint(projection, m_frame, m_handle, m_tool, m_viewAxis, mouse);
    if (!point)
    {
        return m_delta;
    }
    if (std::isnan(m_startPoint.x))
    {
        m_startPoint = *point; // The first answer.
    }
    if (m_tool == GizmoTool::Rotate)
    {
        const glm::dvec3 from = m_startPoint - m_frame.m_origin;
        const glm::dvec3 to = *point - m_frame.m_origin;
        const double angle = GizmoMath::GetAngle(from, to, m_delta.m_axis);
        // By the shortest way since the last one, which counts the turns.
        double step = angle - m_lastAngle;
        step -= 360.0 * std::round(step / 360.0);
        m_lastAngle = angle;
        m_totalAngle += step;
        m_delta.m_angle = GizmoMath::Snap(m_totalAngle, settings.rotationSnap);
        return m_delta;
    }

    const glm::dvec3 offset = *point - m_startPoint;
    if (m_handle.m_kind == Kind::View)
    {
        for (int i = 0; i < 3; ++i)
        {
            m_delta.m_translation[i] = GizmoMath::Snap(offset[i], settings.translationSnap);
        }
        return m_delta;
    }
    // Along the axes of the handle, so that the steps are those of the local space too.
    glm::dvec3 translation(0.0);
    for (std::uint8_t i = 0; i < 3; ++i)
    {
        if ((m_handle.m_kind == Kind::Axis) == (i == m_handle.m_axis))
        {
            const double along = GizmoMath::Snap(glm::dot(offset, m_frame.m_axes[i]), settings.translationSnap);
            translation += m_frame.m_axes[i] * along;
        }
    }
    m_delta.m_translation = translation;
    return m_delta;
}

} // namespace reality::editor
