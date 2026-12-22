#pragma once

#include <RealityCore/Math/Glm.h>

#include <cstdint>
#include <span>

namespace reality::renderer
{

// The error of a simplified mesh, in pixels of the screen: how the CPU and Shaders/Culling/LodMetric.hlsli choose the
// detail, of whole LODs and of clusters. Both must do the same operations in the same order, and the shader declares
// them precise, because two shaders have to agree about each border between clusters.
//
// The distance is the one to the nearest point of a sphere and not the one along the view direction: turning the camera
// changes nothing. A sphere inside of another one is never nearer than it, so the error never decreases when going up
// in the hierarchy.
//
// Source: Karis, Stubbe and Wihlidal, "A Deep Dive into Nanite Virtualized Geometry", SIGGRAPH 2021. Pure functions.
class LodMetric
{
public:
    LodMetric() = delete;

    // Pixels of one meter at one meter of distance, divided by the allowed pixels:
    // projection[1][1] * heightPixels / 2 / maxErrorPixels. maxErrorPixels: greater than zero (asserted).
    static float GetErrorScale(const glm::mat4& projection, std::uint32_t heightPixels, float maxErrorPixels) noexcept;

    // max(length(center) - radius, minDistance), relative to the camera and with the scale of the instance.
    static float GetDistance(const glm::vec3& center, float radius, float minDistance) noexcept;

    // error * maxScale * errorScale <= distance. error: meters in the space of the mesh. False for the largest float, also
    // if the product is infinite.
    static bool IsAcceptable(float error, float maxScale, float errorScale, float distance) noexcept;

    // The least detailed LOD whose error is acceptable: errors is not decreasing and starts with 0, so there is always
    // one. Not empty (asserted).
    static std::uint32_t SelectLod(std::span<const float> errors, float maxScale, float errorScale,
                                   float distance) noexcept;
};

} // namespace reality::renderer
