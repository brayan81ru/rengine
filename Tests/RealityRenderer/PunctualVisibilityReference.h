#pragma once

#include "SunVisibilityReference.h"

#include <RealityCore/Math/Glm.h>

#include <cstdint>
#include <span>

// How much of the spherical source of a point or spot light a point sees, without shadow maps: what the filters are compared
// with, as SunVisibilityReference for the Sun. It shares no code with the renderer. In double and in the CPU.
class PunctualVisibilityReference
{
public:
    using Triangle = SunVisibilityReference::Triangle;

    PunctualVisibilityReference() = delete;

    // The radius of the penumbra on the plane of an edge that is perpendicular to the light, for
    // SunVisibilityReference::GetHalfPlane: sourceRadius * (receiver - caster) / receiver. Distances from the center of the
    // light, meters, with sourceRadius < caster < receiver.
    static double GetPenumbraRadius(double sourceRadius, double caster, double receiver) noexcept;

    // Segments from the point to sampleCount places of the disc with which the sphere is seen from it, all of them of the
    // same area and always the same ones. Both faces of a triangle block, and nothing beyond the source does. origin: already
    // out of its own surface, and out of the sphere.
    static double Trace(std::span<const Triangle> triangles, const glm::dvec3& origin, const glm::dvec3& light,
                        double sourceRadius, std::uint32_t sampleCount);
};
