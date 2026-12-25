#include <RealityEditor/Gizmos/GizmoGeometry.h>

#include <RealityEditor/Viewport/ViewportProjection.h>

#include <algorithm>
#include <cmath>
#include <limits>
#include <numbers>

namespace reality::editor
{
namespace
{

// The sizes of the previous editor (TransformGizmo.cpp), at 100 %.
constexpr float kAxisPixels = 122.0f;
constexpr float kAxisHitRadius = 14.0f;
constexpr float kRingHitRadius = 15.0f;
constexpr float kCenterHitRadius = 17.0f;
constexpr float kPlaneHitPadding = 4.0f;
constexpr float kViewRingPixels = 118.0f;
constexpr float kViewRingHitRadius = 14.0f;
constexpr double kRingRadius = 0.8; // Of the length of an axis.
constexpr double kRingBackfaceCutoff = 0.12;
constexpr double kPlaneCenter = 0.28;
constexpr double kPlaneHalf = 0.12;
constexpr double kHiddenAxis = 0.98; // Cosine with the direction of sight.
constexpr double kHiddenPlane = 0.1;
constexpr int kRingSegments = 96;

float Distance(const ImVec2& a, const ImVec2& b) noexcept
{
    return std::hypot(a.x - b.x, a.y - b.y);
}

float DistanceToSegment(const ImVec2& point, const ImVec2& a, const ImVec2& b) noexcept
{
    const ImVec2 ab(b.x - a.x, b.y - a.y);
    const float squared = ab.x * ab.x + ab.y * ab.y;
    if (squared < 1.0e-6f)
    {
        return Distance(point, a);
    }
    const float t = std::clamp(((point.x - a.x) * ab.x + (point.y - a.y) * ab.y) / squared, 0.0f, 1.0f);
    return Distance(point, ImVec2(a.x + ab.x * t, a.y + ab.y * t));
}

// Inside, or nearer than padding to an edge.
bool IsInPolygon(const ImVec2& point, const std::vector<ImVec2>& polygon, float padding) noexcept
{
    if (polygon.size() < 3)
    {
        return false;
    }
    bool isInside = false;
    ImVec2 previous = polygon.back();
    for (const ImVec2& current : polygon)
    {
        if (DistanceToSegment(point, previous, current) <= padding)
        {
            return true;
        }
        if ((current.y > point.y) != (previous.y > point.y)
            && point.x < (previous.x - current.x) * (point.y - current.y) / (previous.y - current.y) + current.x)
        {
            isInside = !isInside;
        }
        previous = current;
    }
    return isInside;
}

float DistanceToRing(const ImVec2& point, const std::vector<GizmoGeometry::RingPoint>& ring) noexcept
{
    float best = std::numeric_limits<float>::max();
    for (std::size_t i = 0; i < ring.size(); ++i)
    {
        best = std::min(best, ring[i].isStart ? Distance(point, ring[i].position)
                                              : DistanceToSegment(point, ring[i - 1].position, ring[i].position));
    }
    return best;
}

} // namespace

GizmoGeometry::GizmoGeometry(const ViewportProjection& projection, const GizmoFrame& frame, GizmoTool tool,
                             float scale)
    : m_tool(tool)
    , m_scale(scale)
{
    const std::optional<ImVec2> origin = projection.ToScreen(frame.m_origin);
    if (tool == GizmoTool::Select || !origin)
    {
        return;
    }
    m_isVisible = true;
    m_origin = *origin;
    const double length = projection.GetUnitSize(frame.m_origin) * static_cast<double>(kAxisPixels * scale);
    const glm::dvec3 sight = glm::normalize(frame.m_origin - projection.GetCameraPosition());

    if (tool != GizmoTool::Rotate)
    {
        for (std::size_t i = 0; i < 3; ++i)
        {
            const std::optional<ImVec2> end = projection.ToScreen(frame.m_origin + frame.m_axes[i] * length);
            if (end && std::abs(glm::dot(frame.m_axes[i], sight)) < kHiddenAxis)
            {
                m_axes[i] = {*end, true};
            }
        }
    }
    if (tool == GizmoTool::Translate)
    {
        for (std::size_t i = 0; i < 3; ++i)
        {
            if (std::abs(glm::dot(frame.m_axes[i], sight)) < kHiddenPlane)
            {
                continue;
            }
            const glm::dvec3& a = frame.m_axes[(i + 1) % 3];
            const glm::dvec3& b = frame.m_axes[(i + 2) % 3];
            const glm::dvec3 center = frame.m_origin + (a + b) * (length * kPlaneCenter);
            const double half = length * kPlaneHalf;
            for (const glm::dvec3& corner : {center - a * half - b * half, center + a * half - b * half,
                                             center + a * half + b * half, center - a * half + b * half})
            {
                const std::optional<ImVec2> screen = projection.ToScreen(corner);
                if (!screen)
                {
                    m_planes[i].clear();
                    break;
                }
                m_planes[i].push_back(*screen);
            }
        }
    }
    if (tool != GizmoTool::Rotate)
    {
        return;
    }
    constexpr double kStep = 2.0 * std::numbers::pi / kRingSegments;
    const double radius = length * kRingRadius;
    for (std::size_t i = 0; i < 3; ++i)
    {
        const glm::dvec3& a = frame.m_axes[(i + 1) % 3];
        const glm::dvec3& b = frame.m_axes[(i + 2) % 3];
        m_rings[i].reserve(kRingSegments + 1);
        bool isStart = true;
        for (int step = 0; step <= kRingSegments; ++step)
        {
            const double angle = kStep * step;
            const glm::dvec3 offset = (a * std::cos(angle) + b * std::sin(angle)) * radius;
            std::optional<ImVec2> screen;
            if (glm::dot(offset, projection.GetForward()) <= radius * kRingBackfaceCutoff)
            {
                screen = projection.ToScreen(frame.m_origin + offset);
            }
            if (screen)
            {
                m_rings[i].push_back({*screen, isStart});
            }
            isStart = !screen;
        }
    }
    const float viewRadius = kViewRingPixels * scale;
    m_rings[3].reserve(kRingSegments + 1);
    for (int step = 0; step <= kRingSegments; ++step)
    {
        const float angle = static_cast<float>(kStep * step);
        m_rings[3].push_back(
            {ImVec2(m_origin.x + std::cos(angle) * viewRadius, m_origin.y + std::sin(angle) * viewRadius), step == 0});
    }
}

GizmoHandle GizmoGeometry::HitTest(const ImVec2& mouse) const noexcept
{
    using Kind = GizmoHandle::Kind;
    if (!m_isVisible)
    {
        return {};
    }
    GizmoHandle best;
    if (m_tool == GizmoTool::Rotate)
    {
        float nearest = kRingHitRadius * m_scale;
        for (std::uint8_t i = 0; i < 3; ++i)
        {
            if (const float distance = DistanceToRing(mouse, m_rings[i]); distance < nearest)
            {
                nearest = distance;
                best = {Kind::Axis, i};
            }
        }
        const float view = DistanceToRing(mouse, m_rings[3]);
        if (view < kViewRingHitRadius * m_scale && (!best || view < nearest))
        {
            best = {Kind::View, 0};
        }
        return best;
    }
    if (Distance(mouse, m_origin) < kCenterHitRadius * m_scale)
    {
        return {m_tool == GizmoTool::Translate ? Kind::View : Kind::Uniform, 0};
    }
    for (std::uint8_t i = 0; i < 3; ++i)
    {
        if (IsInPolygon(mouse, m_planes[i], kPlaneHitPadding * m_scale))
        {
            return {Kind::Plane, i};
        }
    }
    float nearest = kAxisHitRadius * m_scale;
    for (std::uint8_t i = 0; i < 3; ++i)
    {
        if (!m_axes[i].isVisible)
        {
            continue;
        }
        if (const float distance = DistanceToSegment(mouse, m_origin, m_axes[i].end); distance < nearest)
        {
            nearest = distance;
            best = {Kind::Axis, i};
        }
    }
    return best;
}

} // namespace reality::editor
