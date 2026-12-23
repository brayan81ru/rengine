#include "SunVisibilityReference.h"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace
{

// Both faces. Source: Moller and Trumbore, "Fast, Minimum Storage Ray/Triangle Intersection", JGT 2(1), 1997.
bool Hits(const SunVisibilityReference::Triangle& triangle, const glm::dvec3& origin, const glm::dvec3& direction) noexcept
{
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
    return u >= 0.0 && v >= 0.0 && u + v <= 1.0 && glm::dot(ac, q) / determinant > 0.0;
}

} // namespace

double SunVisibilityReference::GetHalfPlane(double offset, double radius) noexcept
{
    if (!(radius > 0.0))
    {
        return offset > 0.0 ? 1.0 : 0.0;
    }
    const double x = std::clamp(offset / radius, -1.0, 1.0);
    return 0.5 + (x * std::sqrt(1.0 - x * x) + std::asin(x)) / std::numbers::pi;
}

double SunVisibilityReference::Trace(std::span<const Triangle> triangles, const glm::dvec3& origin,
                                     const glm::dvec3& toLight, double angularRadius, std::uint32_t sampleCount)
{
    const glm::dvec3 axis = std::abs(toLight.y) < 0.9 ? glm::dvec3(0.0, 1.0, 0.0) : glm::dvec3(1.0, 0.0, 0.0);
    const glm::dvec3 right = glm::normalize(glm::cross(axis, toLight));
    const glm::dvec3 up = glm::cross(toLight, right);
    std::uint32_t seen = 0;
    for (std::uint32_t i = 0; i < sampleCount; ++i)
    {
        // The solid angle is uniform in the cosine.
        const double cosine = 1.0 - (1.0 - std::cos(angularRadius)) * (i + 0.5) / sampleCount;
        const double sine = std::sqrt(1.0 - cosine * cosine);
        const double turn = 2.0 * std::numbers::pi * std::fmod(i * 0.6180339887498949, 1.0);
        const glm::dvec3 direction = toLight * cosine + (right * std::cos(turn) + up * std::sin(turn)) * sine;
        seen += std::ranges::none_of(triangles, [&](const Triangle& triangle) { return Hits(triangle, origin, direction); })
            ? 1u
            : 0u;
    }
    return static_cast<double>(seen) / sampleCount;
}
