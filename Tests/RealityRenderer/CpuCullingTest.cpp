#include "GpuSceneFixture.h"

#include "Culling/CullingSettings.h"
#include "Culling/LodMetric.h"

#include <RealityCore/Math/Frustum.h>

#include <doctest/doctest.h>

#include <glm/gtc/quaternion.hpp>

#include <cmath>
#include <cstddef>
#include <random>
#include <utility>
#include <vector>

using namespace reality::core;
using namespace reality::renderer;
using Draw = GpuSceneFixture::Draw;

TEST_CASE("CpuCulling: the draws by variant and submesh, each one with its material")
{
    GpuSceneFixture f;
    f.Add(f.ball, f.masked, f.twoSided);
    f.Add(f.box, f.twoSided, f.opaque);
    f.Add(f.ball, f.opaque, f.opaque);
    f.Add(f.box, f.opaque, AssetId{});
    f.Update();
    const std::uint32_t opaque = f.IndexOf(f.opaque);
    const std::uint32_t masked = f.IndexOf(f.masked);
    const std::uint32_t twoSided = f.IndexOf(f.twoSided);
    const std::uint32_t box = f.GetMesh(f.box).lods[0].firstIndex;
    const std::uint32_t ball = f.GetMesh(f.ball).lods[0].firstIndex;
    const std::uint32_t boxLod = f.GetMesh(f.box).firstLod;
    const std::uint32_t ballLod = f.GetMesh(f.ball).firstLod;
    REQUIRE(box < ball);
    // Submeshes start at the indices 0 and 3.
    const std::vector<Draw> expected{{0, box, 3, opaque, boxLod},
                                     {0, box + 3, 1, opaque, boxLod},
                                     {0, box + 3, 3, 0, boxLod},
                                     {0, ball, 2, opaque, ballLod},
                                     {0, ball + 3, 2, opaque, ballLod},
                                     {2, box, 1, twoSided, boxLod},
                                     {2, ball + 3, 0, twoSided, ballLod},
                                     {4, ball, 0, masked, ballLod}};
    CHECK(f.GetDraws() == expected);
    CHECK(f.culling->GetCounters().instances == 4);
    CHECK(f.culling->GetCounters().visibleInstances == 4);
    CHECK(f.culling->GetCounters().triangles == 8);
    CHECK(f.culling->GetCounters().droppedItems == 0);
}

TEST_CASE("CpuCulling: what is not loaded and what blends is left out")
{
    GpuSceneFixture f;
    f.Add(AssetId{99}, f.opaque, f.opaque);
    f.Add(f.box, f.blend, f.blend);
    f.Add(f.box, f.blend, f.opaque);
    f.Add(f.box, f.opaque, f.opaque).materialCount = 1; // Not one for each slot: the default material.
    f.Update();
    const std::uint32_t box = f.GetMesh(f.box).lods[0].firstIndex;
    const std::uint32_t lod = f.GetMesh(f.box).firstLod;
    const std::uint32_t opaque = f.IndexOf(f.opaque);
    CHECK(f.GetDraws() == std::vector<Draw>{{0, box, 2, opaque, lod}, {0, box + 3, 1, opaque, lod}, {0, box + 3, 2, 0, lod}});
    CHECK(f.culling->GetCounters().instances == 3);
    CHECK(f.culling->GetCounters().frustumCulledInstances == 0);
}

TEST_CASE("CpuCulling: frustum")
{
    GpuSceneFixture f;
    f.Add(f.box, f.opaque, f.opaque, {0.0, 0.0, 5.0}); // Behind.
    f.Add(f.box, f.opaque, f.opaque, {0.0, 0.0, -5.0});
    f.Add(f.box, f.opaque, f.opaque, {20.0, 0.0, -5.0});
    f.Add(f.box, f.opaque, f.opaque, {5.2, 0.0, -5.0}); // On the edge.
    f.Update();
    CHECK(f.culling->GetCounters().instances == 4);
    CHECK(f.culling->GetCounters().frustumCulledInstances == 2);
    CHECK(f.culling->GetCounters().visibleInstances == 2);
    CHECK(f.GetDraws().size() == 4);
    f.view.isFrustumCulling = false;
    f.Update();
    CHECK(f.culling->GetCounters().frustumCulledInstances == 0);
    CHECK(f.GetDraws().size() == 8);
}

TEST_CASE("CpuCulling: the same decisions as core::Frustum with the bounds of RelativeScene")
{
    GpuSceneFixture f;
    std::mt19937 random(5);
    std::uniform_real_distribution<double> unit(-1.0, 1.0);
    for (int i = 0; i < 4000; ++i)
    {
        MeshProxy& proxy = f.Add(i % 2 == 0 ? f.box : f.ball, f.opaque, f.opaque,
                                 {unit(random) * 20.0, unit(random) * 20.0, unit(random) * 20.0});
        proxy.world.m_rotation =
            glm::angleAxis(unit(random) * 3.0, glm::normalize(glm::dvec3(unit(random), unit(random), 0.1)));
        proxy.world.m_scale = {unit(random) * 3.0, unit(random) * 3.0, unit(random) * 3.0};
        proxy.localBounds = Aabb(glm::vec3(-0.5f, 0.0f, -2.0f), glm::vec3(0.75f, 1.0f, 1.0f));
    }
    f.Update();
    const Frustum frustum(f.view.viewProjection);
    std::uint32_t culled = 0;
    for (const MeshInstance& instance : f.relative.GetMeshes())
    {
        culled += frustum.Intersects(instance.bounds) ? 0u : 1u;
    }
    CHECK(culled > 1000);
    CHECK(culled < 3900);
    // An object that touches a plane may fall on the other side.
    const std::uint32_t result = f.culling->GetCounters().frustumCulledInstances;
    CHECK(result + 1 >= culled);
    CHECK(result <= culled + 1);
}

TEST_CASE("CpuCulling: the level of detail, forced and by its error")
{
    GpuSceneFixture f;
    f.Add(f.box, f.opaque, f.masked, {0.0, 0.0, -10.0});
    f.Update();
    const GpuMesh& mesh = f.GetMesh(f.box);
    for (const int lod : {1, 2, 0x7FFFFFFF})
    {
        f.view.forcedLod = lod;
        f.Update();
        CHECK(f.GetDraws()
              == std::vector<Draw>{{0, mesh.lods[1].firstIndex, 0, f.IndexOf(f.opaque), mesh.firstLod + 1}});
    }
    f.view.forcedLod = 0;
    f.Update();
    CHECK(f.GetDraws().size() == 2);

    // Its error is of 0.5 m, and its nearest point is at 10 m less the radius of the sphere of its bounds.
    f.view.forcedLod = -1;
    const float distance = 10.0f - std::sqrt(0.75f);
    const auto getLod = [&] {
        f.Update();
        return f.GetDraws()[0].lod - mesh.firstLod;
    };
    f.view.errorScale = distance / 0.5f * 0.999f;
    CHECK(getLod() == 1);
    f.view.errorScale = distance / 0.5f * 1.001f;
    CHECK(getLod() == 0);
    // Turning the camera, or the object, changes nothing.
    f.view.errorScale = distance / 0.5f * 0.999f;
    f.scene.meshes[0].world.m_rotation = glm::angleAxis(0.7, glm::dvec3(0.0, 1.0, 0.0));
    CHECK(getLod() == 1);
    // The error grows with the object.
    f.scene.meshes[0].world.m_scale = glm::dvec3(1.0, 1.1, 1.0);
    CHECK(getLod() == 0);
}

TEST_CASE("CpuCulling: the selection has only the selected objects, with the same detail")
{
    GpuSceneFixture f;
    f.Add(f.ball, f.masked, f.twoSided).isSelected = true;
    f.Add(f.box, f.opaque, f.opaque);
    f.Add(f.box, f.twoSided, f.blend).isSelected = true;
    f.Add(f.box, f.opaque, f.opaque, {0.0, 0.0, 5.0}).isSelected = true; // Out of the view.
    f.Update();
    std::vector<Draw> expected;
    for (const Draw& draw : f.GetDraws())
    {
        if (draw.slot != 1)
        {
            expected.push_back(draw);
        }
    }
    f.Update(f.view.ForSelection());
    CHECK(expected.size() == 3);
    CHECK(f.GetDraws() == expected);
    CHECK(f.culling->GetCounters().instances == 3);
    CHECK(f.culling->GetCounters().frustumCulledInstances == 1);

    for (MeshProxy& mesh : f.scene.meshes)
    {
        mesh.isSelected = false;
    }
    f.Update(f.view.ForSelection());
    CHECK(f.GetDraws().empty());
}

TEST_CASE("CpuCulling: every instance is within the range of its command")
{
    GpuSceneFixture f;
    std::mt19937 random(9);
    const std::vector<AssetId> materials{f.opaque, f.masked, f.twoSided, f.blend};
    for (int i = 0; i < 10000; ++i)
    {
        f.Add(random() % 2 == 0 ? f.box : f.ball, materials[random() % 4], materials[random() % 4],
              {static_cast<double>(random() % 40) - 20.0, 0.0, -static_cast<double>(random() % 60)});
    }
    f.view.forcedLod = -1;
    f.view.errorScale = 40.0f;
    f.Update();
    const auto commands = f.culling->GetCommands();
    std::uint32_t wrong = 0;
    for (std::size_t i = 0; i < commands.size(); ++i)
    {
        const std::size_t end = i + 1 < commands.size() ? commands[i + 1].startInstanceLocation
                                                        : f.gpuScene->GetBatches().GetVisibleCapacity();
        wrong += commands[i].startInstanceLocation + commands[i].instanceCount > end ? 1u : 0u;
    }
    CHECK(wrong == 0);
    CHECK(f.culling->GetVisibleDraws().size() == f.gpuScene->GetBatches().GetVisibleCapacity());
    CHECK(f.culling->GetCounters().droppedItems == 0);
    CHECK(f.GetDraws().size() > 5000);
}

TEST_CASE("CpuCulling: 10000 instances need the commands of 10")
{
    const auto count = [](int instances) {
        GpuSceneFixture f;
        for (int i = 0; i < instances; ++i)
        {
            f.Add(i % 2 == 0 ? f.box : f.ball, f.opaque, i % 3 == 0 ? f.masked : f.twoSided);
        }
        f.Update();
        CHECK(f.GetDraws().size() == static_cast<std::size_t>(instances) * 2);
        std::size_t calls = 0; // Of IndirectMeshPass: one for each bucket.
        for (const DrawBatches::Range& range : f.gpuScene->GetBatches().GetBucketRanges())
        {
            calls += range.count != 0 ? 1u : 0u;
        }
        return std::pair(f.culling->GetCommands().size(), calls);
    };
    const auto few = count(10);
    CHECK(few.second == 3);
    CHECK(count(10000) == few);
}

TEST_CASE("CpuCulling: in a shadow map, the same detail wherever the camera is")
{
    GpuSceneFixture f;
    f.Add(f.box, f.opaque, f.masked);
    f.scene.meshes[0].isMovable = false;
    CullingSettings settings;
    for (const double distance : {1.0, 30.0, 400.0})
    {
        CAPTURE(distance);
        f.scene.camera->position = {0.0, 0.0, distance};
        // Everything: the distance of the camera is what changes.
        settings.isFrustumCulling = false;
        const auto getLod = [&](float maxError) {
            f.Update(CullingView::ForShadowMap(glm::mat4(1.0f), maxError, GpuInstanceData::kFlagStaticCaster, settings,
                                               false));
            REQUIRE_FALSE(f.GetDraws().empty());
            return f.GetDraws()[0].lod - f.GetMesh(f.box).firstLod;
        };
        // The error of its LOD 1 is of 0.5 m.
        CHECK(getLod(0.499f) == 0);
        CHECK(getLod(0.501f) == 1);
    }
    f.Update(CullingView::ForShadowMap(glm::mat4(1.0f), 1.0f, GpuInstanceData::kFlagMovableCaster, settings, false));
    CHECK(f.GetDraws().empty());
}
