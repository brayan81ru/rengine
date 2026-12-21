#include <RealityCore/Math/WorldTransform.h>

#include "ScopedAssertRecorder.h"

#include <doctest/doctest.h>

#include <glm/ext/quaternion_trigonometric.hpp>
#include <glm/geometric.hpp>
#include <glm/trigonometric.hpp>

using namespace reality::core;

namespace
{

bool Near(const glm::dvec3& a, const glm::dvec3& b, double tolerance = 1.0e-9)
{
    return glm::length(a - b) <= tolerance;
}

glm::dquat AboutY(double degrees)
{
    return glm::angleAxis(glm::radians(degrees), glm::dvec3(0.0, 1.0, 0.0));
}

WorldTransform Make(const glm::dvec3& position, const glm::dquat& rotation, const glm::dvec3& scale)
{
    return WorldTransform{position, rotation, scale};
}

} // namespace

TEST_CASE("WorldTransform: the default is the identity")
{
    const WorldTransform identity;
    CHECK(identity.TransformPoint(glm::dvec3(1.0, 2.0, 3.0)) == glm::dvec3(1.0, 2.0, 3.0));
}

TEST_CASE("WorldTransform: scale, then rotate, then translate, right handed with +Y up")
{
    const WorldTransform transform = Make(glm::dvec3(10.0, 0.0, 0.0), AboutY(90.0), glm::dvec3(2.0, 1.0, 3.0));
    // +90 degrees about +Y takes +X to -Z and +Z to +X.
    CHECK(Near(transform.TransformPoint(glm::dvec3(1.0, 0.0, 0.0)), glm::dvec3(10.0, 0.0, -2.0)));
    CHECK(Near(transform.TransformPoint(glm::dvec3(0.0, 0.0, 1.0)), glm::dvec3(13.0, 0.0, 0.0)));
}

TEST_CASE("WorldTransform: Compose matches applying local and then parent")
{
    const WorldTransform parent = Make(glm::dvec3(1.0e6, 5.0, -3.0), AboutY(30.0), glm::dvec3(2.0));
    const WorldTransform local = Make(glm::dvec3(1.0, 2.0, 3.0),
                                      glm::angleAxis(glm::radians(45.0), glm::dvec3(1.0, 0.0, 0.0)),
                                      glm::dvec3(1.0, 2.0, 0.5));
    const WorldTransform world = WorldTransform::Compose(parent, local);
    const glm::dvec3 point(0.25, -4.0, 2.0);
    CHECK(Near(world.TransformPoint(point), parent.TransformPoint(local.TransformPoint(point)), 1.0e-8));
    CHECK(glm::length(world.m_rotation) == doctest::Approx(1.0));
}

TEST_CASE("WorldTransform: MakeLocal is the inverse of Compose, also under non uniform scale")
{
    const WorldTransform parent = Make(glm::dvec3(-1.0e6, 7.0, 1.0e6), AboutY(111.0), glm::dvec3(2.0, -0.5, 4.0));
    const WorldTransform local = Make(glm::dvec3(0.001, -20.0, 3.0), AboutY(-20.0), glm::dvec3(1.5, 1.0, -2.0));
    const WorldTransform back = WorldTransform::MakeLocal(parent, WorldTransform::Compose(parent, local));

    CHECK(Near(back.m_position, local.m_position, 1.0e-8));
    CHECK(Near(back.m_scale, local.m_scale));
    CHECK(glm::abs(glm::dot(back.m_rotation, local.m_rotation)) == doctest::Approx(1.0));
}

#if !REALITY_SHIPPING
TEST_CASE("WorldTransform: MakeLocal under a zero scale is a programmer error")
{
    const ScopedAssertRecorder recorder;
    const WorldTransform parent = Make(glm::dvec3(0.0), AboutY(0.0), glm::dvec3(1.0, 0.0, 1.0));
    static_cast<void>(WorldTransform::MakeLocal(parent, WorldTransform{}));
    CHECK(recorder.GetCount() == 1u);
}
#endif

TEST_CASE("WorldTransform: TransformBounds is the tight box of the eight transformed corners")
{
    const WorldTransform transform = Make(glm::dvec3(1.0e6, -2.0, 3.0),
                                          glm::angleAxis(glm::radians(53.0), glm::normalize(glm::dvec3(1.0, 1.0, 1.0))),
                                          glm::dvec3(2.0, -3.0, 0.5));
    const Aabb local(glm::vec3(-1.0f, 0.0f, 2.0f), glm::vec3(3.0f, 5.0f, 4.0f));

    WorldAabb corners;
    for (int i = 0; i < 8; ++i)
    {
        const glm::vec3 corner((i & 1) != 0 ? local.GetMax().x : local.GetMin().x,
                               (i & 2) != 0 ? local.GetMax().y : local.GetMin().y,
                               (i & 4) != 0 ? local.GetMax().z : local.GetMin().z);
        corners.Expand(transform.TransformPoint(glm::dvec3(corner)));
    }

    const WorldAabb bounds = transform.TransformBounds(local);
    CHECK(Near(bounds.GetMin(), corners.GetMin(), 1.0e-8));
    CHECK(Near(bounds.GetMax(), corners.GetMax(), 1.0e-8));
    CHECK(transform.TransformBounds(Aabb()).IsEmpty());
}
