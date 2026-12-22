#include <RealityCore/DebugDraw/DebugShapes.h>

#include "DebugDraw/DebugFinite.h"

#include <RealityCore/Assert/Assert.h>
#include <RealityCore/CVar/CVar.h>
#include <RealityCore/DebugDraw/IDebugDraw.h>

#include <glm/gtc/constants.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>

namespace reality::core
{
namespace
{

CVar<std::int32_t> CVarCircleSegments("r.DebugDraw.CircleSegments", 64,
                                      "Sides of a whole debug circle, limited to [8, 512].");

constexpr std::int32_t kMinCircleSegments = 8;
constexpr std::int32_t kMaxCircleSegments = 512;
constexpr double kAxisHeadFraction = 0.2; // Head of the arrows of Axes, of their length.
constexpr double kParallelTolerance = 1e-9; // Sine of the angle under which Arc takes from as parallel to normal.
constexpr double kSegmentTolerance = 1e-9; // So that rounding does not add a side to an arc.
constexpr std::size_t kBatchSize = 64; // Primitives built on the stack before they are handed over.

std::int32_t GetCircleSegments() noexcept
{
    return std::clamp(CVarCircleSegments.Get(), kMinCircleSegments, kMaxCircleSegments);
}

// A unit vector perpendicular to the unit vector normal.
glm::dvec3 Perpendicular(const glm::dvec3& normal) noexcept
{
    const glm::dvec3 axis =
        std::abs(normal.x) < 0.5 ? glm::dvec3(1.0, 0.0, 0.0) : glm::dvec3(0.0, 1.0, 0.0);
    return glm::normalize(glm::cross(normal, axis));
}

// False, after asserting, if a finite direction is zero; false also if it is not finite.
bool Normalize(const glm::dvec3& direction, glm::dvec3& unit) noexcept
{
    if (!IsFinite(direction))
    {
        return false;
    }
    const double length = glm::length(direction);
    REALITY_ASSERT(length > 0.0);
    if (!(length > 0.0))
    {
        return false;
    }
    unit = direction / length;
    return true;
}

bool IsPositive(double value) noexcept
{
    return std::isfinite(value) && value > 0.0;
}

// u and v: unit vectors of the plane. The arc starts at u and turns towards v if angle is positive.
void Polyline(IDebugDraw& draw, const glm::dvec3& center, const glm::dvec3& u, const glm::dvec3& v, double angle,
              double radius, std::int32_t segments, const DebugStyle& style)
{
    std::array<DebugLine, kBatchSize> batch;
    std::size_t count = 0;
    glm::dvec3 previous = center + u * radius;
    for (std::int32_t i = 1; i <= segments; ++i)
    {
        const double theta = angle * i / segments;
        const glm::dvec3 point = center + (u * std::cos(theta) + v * std::sin(theta)) * radius;
        batch[count++] = {previous, point, style};
        previous = point;
        if (count == batch.size() || i == segments)
        {
            draw.AddLines(std::span(batch.data(), count));
            count = 0;
        }
    }
}

// base: center of the base, at a distance of the length of the head from tip, along the unit vector axis.
void Cone(IDebugDraw& draw, const glm::dvec3& base, const glm::dvec3& tip, const glm::dvec3& axis, double radius,
          const DebugStyle& style)
{
    const glm::dvec3 u = Perpendicular(axis);
    const glm::dvec3 v = glm::cross(axis, u);
    const std::int32_t segments = GetCircleSegments();
    std::array<DebugTriangle, kBatchSize> batch;
    std::size_t count = 0;
    glm::dvec3 previous = base + u * radius;
    for (std::int32_t i = 1; i <= segments; ++i)
    {
        const double theta = glm::two_pi<double>() * i / segments;
        const glm::dvec3 point = base + (u * std::cos(theta) + v * std::sin(theta)) * radius;
        batch[count++] = {previous, point, tip, style}; // Side.
        batch[count++] = {point, previous, base, style}; // Cap.
        previous = point;
        if (count + 2 > batch.size() || i == segments)
        {
            draw.AddTriangles(std::span(batch.data(), count));
            count = 0;
        }
    }
}

// corners: bit 0 of the index chooses x, bit 1 y and bit 2 z.
void BoxEdges(IDebugDraw& draw, const std::array<glm::dvec3, 8>& corners, const DebugStyle& style)
{
    std::array<DebugLine, 12> edges;
    std::size_t count = 0;
    for (std::size_t corner = 0; corner < corners.size(); ++corner)
    {
        for (std::size_t bit = 1; bit < corners.size(); bit <<= 1)
        {
            if ((corner & bit) == 0)
            {
                edges[count++] = {corners[corner], corners[corner | bit], style};
            }
        }
    }
    draw.AddLines(edges);
}

template <class Vector>
std::array<glm::dvec3, 8> Corners(const Vector& min, const Vector& max) noexcept
{
    std::array<glm::dvec3, 8> corners;
    for (std::size_t i = 0; i < corners.size(); ++i)
    {
        corners[i] = glm::dvec3((i & 1) != 0 ? max.x : min.x, (i & 2) != 0 ? max.y : min.y,
                                (i & 4) != 0 ? max.z : min.z);
    }
    return corners;
}

} // namespace

void DebugShapes::Line(IDebugDraw& draw, const glm::dvec3& start, const glm::dvec3& end, const DebugStyle& style)
{
    const DebugLine line{start, end, style};
    draw.AddLines(std::span(&line, 1));
}

void DebugShapes::Arrow(IDebugDraw& draw, const glm::dvec3& start, const glm::dvec3& end, double headLength,
                        const DebugStyle& style)
{
    const double length = glm::length(end - start);
    // An infinite head is limited to the arrow, as any other that is too long.
    if (!IsPositive(length) || !(headLength > 0.0))
    {
        return;
    }
    const glm::dvec3 axis = (end - start) / length;
    const double head = std::min(headLength, length);
    const glm::dvec3 base = end - axis * head;
    // The line stops at the cone: lines are drawn over triangles, and its round end would hide the tip.
    if (head < length)
    {
        Line(draw, start, base, style);
    }
    Cone(draw, base, end, axis, head / 3.0, style);
}

void DebugShapes::Circle(IDebugDraw& draw, const glm::dvec3& center, const glm::dvec3& normal, double radius,
                         const DebugStyle& style)
{
    glm::dvec3 axis;
    if (!IsPositive(radius) || !Normalize(normal, axis))
    {
        return;
    }
    const glm::dvec3 u = Perpendicular(axis);
    Polyline(draw, center, u, glm::cross(axis, u), glm::two_pi<double>(), radius, GetCircleSegments(), style);
}

void DebugShapes::Arc(IDebugDraw& draw, const glm::dvec3& center, const glm::dvec3& normal, const glm::dvec3& from,
                      double angle, double radius, const DebugStyle& style)
{
    glm::dvec3 axis;
    glm::dvec3 direction;
    if (!IsPositive(radius) || std::isnan(angle) || !Normalize(normal, axis) || !Normalize(from, direction))
    {
        return;
    }
    const glm::dvec3 projected = direction - axis * glm::dot(direction, axis);
    const double length = glm::length(projected);
    REALITY_ASSERT(length > kParallelTolerance);
    if (!(length > kParallelTolerance))
    {
        return;
    }
    const double turn = std::clamp(angle, -glm::two_pi<double>(), glm::two_pi<double>());
    const double sides = std::abs(turn) / glm::two_pi<double>() * GetCircleSegments();
    const auto segments = static_cast<std::int32_t>(std::ceil(sides - kSegmentTolerance));
    const glm::dvec3 u = projected / length;
    Polyline(draw, center, u, glm::cross(axis, u), turn, radius, segments, style);
}

void DebugShapes::Box(IDebugDraw& draw, const WorldAabb& box, const DebugStyle& style)
{
    if (!box.IsEmpty())
    {
        BoxEdges(draw, Corners(box.GetMin(), box.GetMax()), style);
    }
}

void DebugShapes::Box(IDebugDraw& draw, const WorldTransform& transform, const Aabb& localBox,
                      const DebugStyle& style)
{
    if (localBox.IsEmpty())
    {
        return;
    }
    std::array<glm::dvec3, 8> corners = Corners(localBox.GetMin(), localBox.GetMax());
    for (glm::dvec3& corner : corners)
    {
        corner = transform.TransformPoint(corner);
    }
    BoxEdges(draw, corners, style);
}

void DebugShapes::Sphere(IDebugDraw& draw, const glm::dvec3& center, double radius, const DebugStyle& style)
{
    Circle(draw, center, {1.0, 0.0, 0.0}, radius, style);
    Circle(draw, center, {0.0, 1.0, 0.0}, radius, style);
    Circle(draw, center, {0.0, 0.0, 1.0}, radius, style);
}

void DebugShapes::Axes(IDebugDraw& draw, const WorldTransform& transform, double length, const DebugStyle& style)
{
    for (int i = 0; i < 3; ++i)
    {
        glm::dvec3 axis(0.0);
        axis[i] = 1.0;
        DebugStyle colored = style;
        colored.m_color = glm::vec4(glm::vec3(axis), style.m_color.a);
        Arrow(draw, transform.m_position, transform.m_position + transform.m_rotation * axis * length,
              length * kAxisHeadFraction, colored);
    }
}

} // namespace reality::core
