#include "SunVisibilityReference.h"

#include <doctest/doctest.h>

#include <array>
#include <cmath>
#include <numbers>

using Triangle = SunVisibilityReference::Triangle;

TEST_CASE("SunVisibilityReference: the half plane")
{
    CHECK(SunVisibilityReference::GetHalfPlane(0.0, 1.0) == doctest::Approx(0.5));
    CHECK(SunVisibilityReference::GetHalfPlane(2.0, 1.0) == doctest::Approx(1.0));
    CHECK(SunVisibilityReference::GetHalfPlane(-2.0, 1.0) == doctest::Approx(0.0));
    CHECK(SunVisibilityReference::GetHalfPlane(0.1, 0.0) == 1.0);
    // Archimedes: half of the radius leaves 1/3 - sqrt(3) / (4 pi) of the disc.
    CHECK(SunVisibilityReference::GetHalfPlane(-0.5, 1.0)
          == doctest::Approx(1.0 / 3.0 - std::sqrt(3.0) / (4.0 * std::numbers::pi)));
}

TEST_CASE("SunVisibilityReference: the rays agree with the half plane, at any angle of the light and of the edge")
{
    constexpr double kFar = 1.0e4;
    for (const double angularRadius : {0.00465, 0.0349})
    {
        for (const glm::dvec3& light : {glm::dvec3(0.0, 1.0, 0.0), glm::dvec3(0.6, 0.7, -0.2)})
        {
            const glm::dvec3 toLight = glm::normalize(light);
            const glm::dvec3 right = glm::normalize(glm::cross(toLight, glm::dvec3(0.3, 0.1, 1.0)));
            const glm::dvec3 up = glm::cross(right, toLight);
            for (const double turn : {0.0, 1.0, 4.0})
            {
                // Perpendicular to the light, at 20 m, with an edge that goes through the center of the disc.
                const glm::dvec3 out = right * std::cos(turn) + up * std::sin(turn);
                const glm::dvec3 along = glm::cross(toLight, out);
                const glm::dvec3 center = toLight * 20.0;
                const std::array<Triangle, 2> plane{
                    Triangle{center - along * kFar, center + along * kFar, center + along * kFar - out * kFar},
                    Triangle{center - along * kFar, center + along * kFar - out * kFar, center - along * kFar - out * kFar}};
                const double radius = 20.0 * std::tan(angularRadius);
                for (int i = -5; i <= 5; ++i)
                {
                    const double offset = 0.23 * i * radius;
                    CHECK(SunVisibilityReference::Trace(plane, out * offset, toLight, angularRadius, 4096)
                          == doctest::Approx(SunVisibilityReference::GetHalfPlane(offset, radius)).epsilon(0.004));
                }
            }
        }
    }
}

TEST_CASE("SunVisibilityReference: what is behind the point does not hide the light")
{
    const std::array<Triangle, 1> triangle{Triangle{{-9.0, -1.0, -9.0}, {9.0, -1.0, -9.0}, {0.0, -1.0, 9.0}}};
    CHECK(SunVisibilityReference::Trace(triangle, glm::dvec3(0.0), {0.0, 1.0, 0.0}, 0.01, 64) == 1.0);
    CHECK(SunVisibilityReference::Trace(triangle, {0.0, -2.0, 0.0}, {0.0, 1.0, 0.0}, 0.01, 64) == 0.0);
}
