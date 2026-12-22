#pragma once

#include <RealityCore/DebugDraw/DebugStyle.h>
#include <RealityCore/Math/Aabb.h>
#include <RealityCore/Math/Glm.h>
#include <RealityCore/Math/WorldTransform.h>

namespace reality::core
{

class IDebugDraw;

// The shapes of the gizmos, made of lines and triangles. World space, meters and radians.
//
// Directions need not be normalized, but must not be zero (asserted). A radius or a length that is not positive draws
// nothing.
//
// CVar r.DebugDraw.CircleSegments: sides of a whole circle; an arc has its part, rounded up. Defaults to 64, limited
// to [8, 512].
//
// Stateless. Threads: those of the IDebugDraw.
class DebugShapes
{
public:
    DebugShapes() = delete;

    static void Line(IDebugDraw& draw, const glm::dvec3& start, const glm::dvec3& end, const DebugStyle& style = {});

    // A line and a solid cone whose tip is end. headLength: in meters, limited to the length of the arrow. The radius
    // of the cone is a third of it.
    static void Arrow(IDebugDraw& draw, const glm::dvec3& start, const glm::dvec3& end, double headLength,
                      const DebugStyle& style = {});

    static void Circle(IDebugDraw& draw, const glm::dvec3& center, const glm::dvec3& normal, double radius,
                       const DebugStyle& style = {});

    // From the direction from, projected on the plane of normal and not parallel to it (asserted), counterclockwise
    // when normal points to the viewer. angle: a negative one goes the other way; limited to a whole turn.
    static void Arc(IDebugDraw& draw, const glm::dvec3& center, const glm::dvec3& normal, const glm::dvec3& from,
                    double angle, double radius, const DebugStyle& style = {});

    // The twelve edges. Nothing if it is empty.
    static void Box(IDebugDraw& draw, const WorldAabb& box, const DebugStyle& style = {});
    static void Box(IDebugDraw& draw, const WorldTransform& transform, const Aabb& localBox,
                    const DebugStyle& style = {});

    // Three circles, one around each axis of the world.
    static void Sphere(IDebugDraw& draw, const glm::dvec3& center, double radius, const DebugStyle& style = {});

    // The axes of a transform as arrows: X red, Y green and Z blue. The scale is ignored, and so is the color of the
    // style, except its opacity.
    static void Axes(IDebugDraw& draw, const WorldTransform& transform, double length, const DebugStyle& style = {});
};

} // namespace reality::core
