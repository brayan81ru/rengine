#pragma once

#include <RealityCore/Math/Glm.h>

#include <cstdint>
#include <span>

// How much of the disc of a directional light a point sees, without shadow maps: what the filters are compared with. It
// shares no code with the renderer. In double and in the CPU.
class SunVisibilityReference
{
public:
    struct Triangle
    {
        glm::dvec3 a{0.0};
        glm::dvec3 b{0.0};
        glm::dvec3 c{0.0};
    };

    SunVisibilityReference() = delete;

    // The exact one for an edge that is straight and infinite, at the same distance of the light for all the disc.
    // offset: from the point to the edge in the plane perpendicular to the light, positive if the center of the disc is
    // seen. radius: of the penumbra, distance along the light to the edge * tan(angularRadius). With x = offset / radius
    // limited to [-1, 1]: 0.5 + (x * sqrt(1 - x^2) + asin(x)) / pi.
    static double GetHalfPlane(double offset, double radius) noexcept;

    // Rays from the point to sampleCount directions of the disc, all of them of the same solid angle and always the same
    // ones. Both faces of a triangle block, as in ShadowDepthPass. origin: already out of its own surface.
    // toLight: normalized. angularRadius: radians, half of the disc.
    static double Trace(std::span<const Triangle> triangles, const glm::dvec3& origin, const glm::dvec3& toLight,
                        double angularRadius, std::uint32_t sampleCount);
};
