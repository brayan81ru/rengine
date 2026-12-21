#include <RealityCore/Math/Frustum.h>

#include "AllocationCounter.h"

#include <doctest/doctest.h>

#include <glm/ext/matrix_clip_space.hpp>
#include <glm/ext/matrix_transform.hpp>
#include <glm/trigonometric.hpp>

#include <cmath>

using namespace reality::core;

namespace
{

constexpr float kNear = 1.0f;
constexpr float kFar = 100.0f;
const glm::vec3 kUp(0.0f, 1.0f, 0.0f);

// Square, 90 degrees: at distance d the frustum spans [-d, d] in x and y.
glm::mat4 Perspective(float zNear, float zFar)
{
    return glm::perspective(glm::radians(90.0f), 1.0f, zNear, zFar);
}

glm::mat4 InfinitePerspective(bool reversed)
{
    glm::mat4 projection = Perspective(kNear, kFar);
    projection[2][2] = reversed ? 0.0f : -1.0f;
    projection[3][2] = reversed ? kNear : -kNear;
    return projection;
}

Aabb Cube(const glm::vec3& center, float halfSize = 0.25f)
{
    return Aabb(center - glm::vec3(halfSize), center + glm::vec3(halfSize));
}

void CheckSides(const Frustum& frustum)
{
    CHECK(frustum.Intersects(Cube(glm::vec3(0.0f, 0.0f, -10.0f))));
    CHECK(frustum.Intersects(Cube(glm::vec3(10.0f, 0.0f, -10.0f)))); // Straddles the right plane.
    CHECK_FALSE(frustum.Intersects(Cube(glm::vec3(12.0f, 0.0f, -10.0f))));
    CHECK_FALSE(frustum.Intersects(Cube(glm::vec3(-12.0f, 0.0f, -10.0f))));
    CHECK_FALSE(frustum.Intersects(Cube(glm::vec3(0.0f, 12.0f, -10.0f))));
    CHECK_FALSE(frustum.Intersects(Cube(glm::vec3(0.0f, -12.0f, -10.0f))));
    CHECK_FALSE(frustum.Intersects(Cube(glm::vec3(0.0f, 0.0f, 10.0f)))); // Behind the camera.
    // Depth [0, 1]: with the [-1, 1] extraction this box would pass the near plane.
    CHECK_FALSE(frustum.Intersects(Cube(glm::vec3(0.0f, 0.0f, -0.6f))));
    CHECK(frustum.Intersects(Cube(glm::vec3(0.0f, 0.0f, -1.1f))));
}

} // namespace

TEST_CASE("Frustum: finite far plane, normal and reversed depth")
{
    for (const bool reversed : {false, true})
    {
        CAPTURE(reversed);
        const Frustum frustum(reversed ? Perspective(kFar, kNear) : Perspective(kNear, kFar));
        CheckSides(frustum);
        CHECK(frustum.Intersects(Cube(glm::vec3(0.0f, 0.0f, -99.0f))));
        CHECK_FALSE(frustum.Intersects(Cube(glm::vec3(0.0f, 0.0f, -101.0f))));

        for (const glm::vec4& plane : frustum.GetPlanes())
        {
            CHECK(glm::length(glm::vec3(plane)) == doctest::Approx(1.0f));
        }
        // Depth 0 is the near plane, or the far one when depth is reversed.
        const glm::vec4& depthZero = frustum.GetPlanes()[4];
        CHECK(depthZero.z == doctest::Approx(reversed ? 1.0f : -1.0f));
        CHECK(depthZero.w == doctest::Approx(reversed ? kFar : -kNear));
    }
}

TEST_CASE("Frustum: an infinite far plane degenerates and rejects nothing")
{
    for (const bool reversed : {false, true})
    {
        CAPTURE(reversed);
        const Frustum frustum(InfinitePerspective(reversed));
        const std::size_t farPlane = reversed ? 4 : 5;
        CHECK(frustum.GetPlanes()[farPlane] == glm::vec4(0.0f, 0.0f, 0.0f, 1.0f));
        CheckSides(frustum);
        CHECK(frustum.Intersects(Cube(glm::vec3(0.0f, 0.0f, -1.0e7f))));
        CHECK(frustum.IntersectsSphere(glm::vec3(0.0f, 0.0f, -1.0e9f), 1.0f));
    }
}

TEST_CASE("Frustum: infinite far plane under a rotated and translated view")
{
    const glm::mat4 view = glm::lookAt(glm::vec3(3.0f, -7.0f, 11.0f), glm::vec3(-20.0f, 5.0f, -13.0f), kUp);
    for (const bool reversed : {false, true})
    {
        const Frustum frustum(InfinitePerspective(reversed) * view);
        CHECK(frustum.GetPlanes()[reversed ? 4 : 5] == glm::vec4(0.0f, 0.0f, 0.0f, 1.0f));
    }
}

TEST_CASE("Frustum: planes are expressed in the space the matrix transforms from")
{
    // Looking along +X from (10, 0, 0).
    const glm::vec3 eye(10.0f, 0.0f, 0.0f);
    const glm::mat4 view = glm::lookAt(eye, eye + glm::vec3(1.0f, 0.0f, 0.0f), kUp);
    const Frustum frustum(Perspective(kNear, kFar) * view);

    CHECK(frustum.Intersects(Cube(glm::vec3(20.0f, 0.0f, 0.0f))));
    CHECK_FALSE(frustum.Intersects(Cube(glm::vec3(0.0f, 0.0f, 0.0f))));
    CHECK_FALSE(frustum.Intersects(Cube(glm::vec3(20.0f, 0.0f, 12.0f))));
}

TEST_CASE("Frustum: orthographic projection")
{
    const Frustum frustum(glm::ortho(-2.0f, 2.0f, -2.0f, 2.0f, 1.0f, 10000.0f));
    CHECK(frustum.Intersects(Cube(glm::vec3(0.0f, 0.0f, -5000.0f))));
    CHECK_FALSE(frustum.Intersects(Cube(glm::vec3(3.0f, 0.0f, -5.0f))));
    CHECK_FALSE(frustum.Intersects(Cube(glm::vec3(0.0f, 0.0f, -10001.0f))));
    CHECK_FALSE(frustum.Intersects(Cube(glm::vec3(0.0f, 0.0f, 0.0f))));
}

TEST_CASE("Frustum: empty boxes, enclosing boxes and spheres")
{
    const Frustum frustum(Perspective(kNear, kFar));
    CHECK_FALSE(frustum.Intersects(Aabb()));
    CHECK(frustum.Intersects(Cube(glm::vec3(0.0f), 1000.0f)));

    CHECK(frustum.IntersectsSphere(glm::vec3(0.0f, 0.0f, -10.0f), 0.0f));
    CHECK(frustum.IntersectsSphere(glm::vec3(0.0f, 0.0f, 0.0f), 1.5f));
    CHECK_FALSE(frustum.IntersectsSphere(glm::vec3(0.0f, 0.0f, 0.0f), 0.5f));
    // Distance to the right plane is (x - d) / sqrt(2).
    CHECK(frustum.IntersectsSphere(glm::vec3(12.0f, 0.0f, -10.0f), 1.5f));
    CHECK_FALSE(frustum.IntersectsSphere(glm::vec3(12.0f, 0.0f, -10.0f), 1.3f));
}

TEST_CASE("Frustum: construction and culling do not allocate")
{
    const glm::mat4 projection = Perspective(kNear, kFar);
    const Aabb box = Cube(glm::vec3(0.0f, 0.0f, -10.0f));

    const std::size_t before = AllocationCounter::GetCount();
    const Frustum frustum(projection);
    const bool visible = frustum.Intersects(box);
    const std::size_t allocations = AllocationCounter::GetCount() - before;

    CHECK(visible);
    CHECK(allocations == 0u);
}
