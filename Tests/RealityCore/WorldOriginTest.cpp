#include <RealityCore/Math/WorldOrigin.h>

#include <doctest/doctest.h>

#include <glm/ext/quaternion_trigonometric.hpp>
#include <glm/geometric.hpp>
#include <glm/trigonometric.hpp>

#include <algorithm>
#include <cmath>

using namespace reality::core;

namespace
{

constexpr double kThousandKilometres = 1.0e6;
constexpr double kMillimetre = 1.0e-3;

// Camera positions 1000 km from the center of the world, with fractional parts.
const glm::dvec3 kCameras[] = {
    {kThousandKilometres + 0.123456789, 1.7, -0.987654321},
    {-0.333333333, -kThousandKilometres - 0.7, 12.000001},
    {5.5, -3.25, kThousandKilometres + 0.0004999},
    {-kThousandKilometres, kThousandKilometres, -kThousandKilometres},
    {577350.269189626, -577350.269189626, 577350.269189626},
};

// Distances from the camera up to 8 km. Far beyond that a float cannot resolve 1 mm.
const double kDistances[] = {0.0, 0.0017, 0.5, 3.14159, 99.999, 1234.5678, 8000.0001};

const glm::dvec3 kDirections[] = {
    {1.0, 0.0, 0.0}, {0.0, -1.0, 0.0}, {0.0, 0.0, 1.0}, {0.6, -0.48, 0.64}, {-0.36, 0.48, -0.8},
};

double Length(const glm::dvec3& v)
{
    return glm::length(v);
}

WorldTransform RotatedTransform(const glm::dvec3& position)
{
    WorldTransform transform;
    transform.m_position = position;
    transform.m_rotation = glm::angleAxis(glm::radians(37.0), glm::normalize(glm::dvec3(1.0, 2.0, -3.0)));
    transform.m_scale = glm::dvec3(2.0, 0.5, -1.5);
    return transform;
}

} // namespace

TEST_CASE("WorldOrigin: at 1000 km the camera relative error stays below 1 mm")
{
    double worst = 0.0;
    for (const glm::dvec3& camera : kCameras)
    {
        const WorldOrigin origin(camera);
        for (const double distance : kDistances)
        {
            for (const glm::dvec3& direction : kDirections)
            {
                const glm::dvec3 world = camera + direction * distance;
                const glm::dvec3 exact = world - camera;
                const glm::vec3 relative = origin.ToRelative(world);
                worst = std::max(worst, Length(glm::dvec3(relative) - exact));
                worst = std::max(worst, Length(origin.ToWorld(relative) - world));
            }
        }
    }
    MESSAGE("worst camera relative error (m): ", worst);
    CHECK(worst < kMillimetre);
}

TEST_CASE("WorldOrigin: vertices through the relative matrix stay below 1 mm at 1000 km")
{
    const glm::vec3 vertices[] = {{0.0f, 0.0f, 0.0f}, {10.0f, -10.0f, 10.0f}, {-0.001f, 7.5f, -3.0f}};

    double worst = 0.0;
    for (const glm::dvec3& camera : kCameras)
    {
        const WorldOrigin origin(camera);
        for (const glm::dvec3& direction : kDirections)
        {
            const WorldTransform transform = RotatedTransform(camera + direction * 2000.0);
            const glm::mat4 matrix = origin.ToRelativeMatrix(transform);
            for (const glm::vec3& vertex : vertices)
            {
                // Evaluated in float, as the GPU does.
                const glm::vec3 relative(matrix * glm::vec4(vertex, 1.0f));
                const glm::dvec3 exact = transform.TransformPoint(glm::dvec3(vertex)) - camera;
                worst = std::max(worst, Length(glm::dvec3(relative) - exact));
            }
        }
    }
    MESSAGE("worst transformed vertex error (m): ", worst);
    CHECK(worst < kMillimetre);
}

TEST_CASE("WorldOrigin: narrowing absolute coordinates would not meet the criterion")
{
    const double world = kThousandKilometres + 0.03;
    CHECK(std::abs(static_cast<double>(static_cast<float>(world)) - world) > 10.0 * kMillimetre);
}

TEST_CASE("WorldOrigin: relative boxes are rounded outwards and contain the exact box")
{
    for (const glm::dvec3& camera : kCameras)
    {
        const WorldOrigin origin(camera);
        for (const double distance : kDistances)
        {
            const glm::dvec3 min = camera + glm::dvec3(distance + 0.1, -distance - 0.2, distance / 3.0);
            const WorldAabb world(min, min + glm::dvec3(0.3, 0.7, 1.1));
            const Aabb relative = origin.ToRelative(world);
            for (int axis = 0; axis < 3; ++axis)
            {
                const double exactMin = world.GetMin()[axis] - camera[axis];
                const double exactMax = world.GetMax()[axis] - camera[axis];
                CHECK(static_cast<double>(relative.GetMin()[axis]) <= exactMin);
                CHECK(static_cast<double>(relative.GetMax()[axis]) >= exactMax);
                CHECK(exactMin - static_cast<double>(relative.GetMin()[axis]) < kMillimetre);
                CHECK(static_cast<double>(relative.GetMax()[axis]) - exactMax < kMillimetre);
            }
        }
    }
}

TEST_CASE("WorldOrigin: exact values are kept, inexact double differences are not rounded inwards")
{
    const WorldOrigin exact(glm::dvec3(1.0, 2.0, 3.0));
    const Aabb same = exact.ToRelative(WorldAabb(glm::dvec3(2.0), glm::dvec3(4.0)));
    CHECK(same.GetMin() == glm::vec3(1.0f, 0.0f, -1.0f));
    CHECK(same.GetMax() == glm::vec3(3.0f, 2.0f, 1.0f));

    // 1 - 1e-20 is 1 in double, but the exact value is below it.
    const WorldOrigin tiny(glm::dvec3(1.0e-20));
    const Aabb below = tiny.ToRelative(WorldAabb(glm::dvec3(1.0), glm::dvec3(2.0)));
    CHECK(below.GetMin().x < 1.0f);
    CHECK(below.GetMax().x == 2.0f);
    const Aabb above = WorldOrigin(glm::dvec3(-1.0e-20)).ToRelative(WorldAabb(glm::dvec3(1.0), glm::dvec3(2.0)));
    CHECK(above.GetMin().x == 1.0f);
    CHECK(above.GetMax().x > 2.0f);
}

TEST_CASE("WorldOrigin: an empty box stays empty")
{
    const WorldOrigin origin(kCameras[0]);
    CHECK(origin.ToRelative(WorldAabb()).IsEmpty());
    CHECK(origin.GetPosition() == kCameras[0]);
}
