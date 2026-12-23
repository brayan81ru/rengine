#include "PunctualVisibilityReference.h"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace
{

// Of the segment from origin to end. Moeller and Trumbore, "Fast, Minimum Storage Ray/Triangle Intersection", 1997.
bool IsBlocking(const PunctualVisibilityReference::Triangle& triangle, const glm::dvec3& origin, const glm::dvec3& end)
{
    const glm::dvec3 direction = end - origin;
    const glm::dvec3 ab = triangle.b - triangle.a;
    const glm::dvec3 ac = triangle.c - triangle.a;
    const glm::dvec3 p = glm::cross(direction, ac);
    const double determinant = glm::dot(ab, p);
    if (std::abs(determinant) < 1.0e-14)
    {
        return false;
    }
    const glm::dvec3 toOrigin = origin - triangle.a;
    const double u = glm::dot(toOrigin, p) / determinant;
    const glm::dvec3 q = glm::cross(toOrigin, ab);
    const double v = glm::dot(direction, q) / determinant;
    const double t = glm::dot(ac, q) / determinant;
    return u >= 0.0 && v >= 0.0 && u + v <= 1.0 && t > 0.0 && t < 1.0;
}

} // namespace

double PunctualVisibilityReference::GetPenumbraRadius(double sourceRadius, double caster, double receiver) noexcept
{
    return sourceRadius * (receiver - caster) / receiver;
}

double PunctualVisibilityReference::Trace(std::span<const Triangle> triangles, const glm::dvec3& origin,
                                          const glm::dvec3& light, double sourceRadius, std::uint32_t sampleCount)
{
    const glm::dvec3 toLight = glm::normalize(light - origin);
    const glm::dvec3 axis = std::abs(toLight.y) < 0.9 ? glm::dvec3(0.0, 1.0, 0.0) : glm::dvec3(1.0, 0.0, 0.0);
    const glm::dvec3 right = glm::normalize(glm::cross(axis, toLight));
    const glm::dvec3 up = glm::cross(toLight, right);
    std::uint32_t seen = 0;
    for (std::uint32_t i = 0; i < sampleCount; ++i)
    {
        const double radius = sourceRadius * std::sqrt((i + 0.5) / sampleCount);
        const double turn = 2.0 * std::numbers::pi * std::fmod(i * 0.6180339887498949, 1.0);
        const glm::dvec3 end = light + (right * std::cos(turn) + up * std::sin(turn)) * radius;
        seen += std::ranges::none_of(triangles, [&](const Triangle& triangle) { return IsBlocking(triangle, origin, end); })
            ? 1u
            : 0u;
    }
    return static_cast<double>(seen) / sampleCount;
}
