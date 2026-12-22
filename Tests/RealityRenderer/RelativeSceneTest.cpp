#include <RealityRenderer/Scene/RelativeScene.h>
#include <RealityRenderer/Scene/SceneProxy.h>

#include "../RealityCore/AllocationCounter.h"

#include <RealityCore/Math/Exposure.h>

#include <doctest/doctest.h>

#include <glm/gtc/quaternion.hpp>

#include <cmath>
#include <cstddef>

using namespace reality::core;
using namespace reality::renderer;

namespace
{

// A camera at offset + (move, 0, 0) looking a bit down and to the side, and two meshes next to offset.
SceneProxy MakeScene(const glm::dvec3& offset, double move)
{
    SceneProxy scene;
    CameraProxy& camera = scene.camera.emplace();
    camera.position = offset + glm::dvec3(move, 1.5, 3.0);
    camera.rotation = glm::angleAxis(0.2, glm::dvec3(0.0, 1.0, 0.0)) * glm::angleAxis(-0.1, glm::dvec3(1.0, 0.0, 0.0));
    camera.projection = glm::mat4(0.0f);
    camera.projection[0][0] = 1.0f;
    camera.projection[1][1] = 2.0f;
    camera.projection[2][3] = -1.0f;
    camera.projection[3][2] = 0.1f;
    camera.ev100 = 14.0f;

    for (int i = 0; i < 2; ++i)
    {
        MeshProxy& mesh = scene.meshes.emplace_back();
        mesh.world.m_position = offset + glm::dvec3(0.125 + i, 0.25, -2.0);
        mesh.world.m_rotation = glm::angleAxis(0.3, glm::dvec3(0.0, 0.0, 1.0));
        mesh.world.m_scale = glm::dvec3(1.0, 2.0, i == 0 ? 1.0 : -1.0);
        mesh.localBounds = Aabb(glm::vec3(-0.5f), glm::vec3(0.5f));
    }
    return scene;
}

glm::vec4 Project(const RelativeScene& scene, std::size_t mesh, const glm::vec3& local)
{
    return scene.GetCamera().viewProjection * scene.GetMeshes()[mesh].localToRelative * glm::vec4(local, 1.0f);
}

void CheckClose(const glm::vec4& value, const glm::vec4& expected, float tolerance)
{
    for (int i = 0; i < 4; ++i)
    {
        CHECK(std::abs(value[i] - expected[i]) <= tolerance);
    }
}

} // namespace

TEST_CASE("RelativeScene: without a camera there are no instances")
{
    RelativeScene relative;
    SceneProxy scene = MakeScene(glm::dvec3(0.0), 0.0);
    CHECK(relative.Build(scene));
    CHECK(relative.GetMeshes().size() == 2);
    scene.camera.reset();
    CHECK_FALSE(relative.Build(scene));
    CHECK(relative.GetMeshes().empty());
}

TEST_CASE("RelativeScene: camera and instances relative to the position of the camera")
{
    const SceneProxy scene = MakeScene(glm::dvec3(10.0, 0.0, 0.0), 0.0);
    RelativeScene relative;
    REQUIRE(relative.Build(scene));
    const RelativeCamera& camera = relative.GetCamera();
    CHECK(camera.origin == scene.camera->position);
    CHECK(camera.exposure == doctest::Approx(Exposure::ToExposure(14.0f)));
    CHECK(camera.projection == scene.camera->projection);
    CHECK(camera.viewProjection == camera.projection * camera.view);

    // What is ahead of the camera ends up along -Z of view space, and the camera at its origin.
    const glm::dvec3 ahead = scene.camera->rotation * glm::dvec3(0.0, 0.0, -5.0);
    const glm::vec4 viewed = camera.view * glm::vec4(glm::vec3(ahead), 1.0f);
    CheckClose(viewed, glm::vec4(0.0f, 0.0f, -5.0f, 1.0f), 1.0e-6f);
    CHECK(camera.view[3] == glm::vec4(0.0f, 0.0f, 0.0f, 1.0f));

    const MeshInstance& first = relative.GetMeshes()[0];
    CHECK(first.localToRelative[3] == glm::vec4(0.125f, -1.25f, -5.0f, 1.0f));
    CHECK(first.proxyIndex == 0);
    CHECK_FALSE(first.isMirrored);
    CHECK(relative.GetMeshes()[1].proxyIndex == 1);
    CHECK(relative.GetMeshes()[1].isMirrored);
    CHECK(first.bounds.Contains(glm::vec3(first.localToRelative[3])));
}

TEST_CASE("RelativeScene: mirrored with an odd number of negative axes")
{
    SceneProxy scene = MakeScene(glm::dvec3(0.0), 0.0);
    RelativeScene relative;
    for (int mask = 0; mask < 8; ++mask)
    {
        scene.meshes[0].world.m_scale =
            glm::dvec3((mask & 1) != 0 ? -1.0 : 1.0, (mask & 2) != 0 ? -1.0 : 1.0, (mask & 4) != 0 ? -1.0 : 1.0);
        REQUIRE(relative.Build(scene));
        CHECK(relative.GetMeshes()[0].isMirrored == (mask == 1 || mask == 2 || mask == 4 || mask == 7));
    }
}

TEST_CASE("RelativeScene: at 1000 km the results match those at the origin while the camera moves by millimeters")
{
    const glm::dvec3 far(1'000'000.0, 1'000'000.0, -1'000'000.0);
    RelativeScene atOrigin;
    RelativeScene atDistance;
    float previousX = 0.0f;
    for (int step = 0; step < 200; ++step)
    {
        const double move = 0.001 * step;
        REQUIRE(atOrigin.Build(MakeScene(glm::dvec3(0.0), move)));
        REQUIRE(atDistance.Build(MakeScene(far, move)));
        for (std::size_t mesh = 0; mesh < 2; ++mesh)
        {
            // The spacing of double at 1000 km is about 0.1 nm: only the rounding to float is left.
            CheckClose(Project(atDistance, mesh, glm::vec3(0.5f)), Project(atOrigin, mesh, glm::vec3(0.5f)),
                       2.0e-6f);
        }
        // And it moves at every step: a float world position would stay still and jump every 6 cm.
        const float x = atDistance.GetMeshes()[0].localToRelative[3].x;
        if (step > 0)
        {
            CHECK(previousX - x == doctest::Approx(0.001f).epsilon(0.001));
        }
        previousX = x;
    }
}

TEST_CASE("RelativeScene: building again allocates nothing")
{
    const SceneProxy scene = MakeScene(glm::dvec3(0.0), 0.0);
    RelativeScene relative;
    REQUIRE(relative.Build(scene));
    const std::size_t before = AllocationCounter::GetCount();
    for (int frame = 0; frame < 100; ++frame)
    {
        relative.Build(scene);
    }
    CHECK(AllocationCounter::GetCount() == before);
}
