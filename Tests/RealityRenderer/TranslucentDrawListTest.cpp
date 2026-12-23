#include "GpuSceneFixture.h"

#include "ForwardPlus/TranslucentDrawList.h"

#include <doctest/doctest.h>

#include <glm/gtc/quaternion.hpp>

#include <cstdint>
#include <numbers>
#include <vector>

using namespace reality::core;
using namespace reality::renderer;

namespace
{

struct TranslucentFixture : GpuSceneFixture
{
    std::span<const TranslucentDraw> Build()
    {
        Update();
        list.Build(scene, *gpuScene, resources->GetMeshes(), *resources, view);
        return list.GetDraws();
    }

    // The slots, from the first one that is drawn.
    std::vector<std::uint32_t> GetOrder()
    {
        std::vector<std::uint32_t> order;
        for (const TranslucentDraw& draw : Build())
        {
            order.push_back(draw.data.instance);
        }
        return order;
    }

    TranslucentDrawList list;
};

using Order = std::vector<std::uint32_t>;

} // namespace

TEST_CASE("TranslucentDrawList: only the submeshes that blend, each one with its indices and its material")
{
    TranslucentFixture f;
    const AssetId twoSided =
        f.AddMaterial("BlendTwoSided", MaterialBuilder().Blend(MaterialBlendMode::Blend).TwoSided());
    f.Add(f.box, f.opaque, f.masked);
    f.Add(f.ball, f.opaque, f.blend);
    f.Add(f.box, twoSided, f.opaque, {0.0, 0.0, -4.0}).world.m_scale.x = -1.0;
    f.Add(AssetId{99}, f.blend, f.blend);
    const std::span<const TranslucentDraw> draws = f.Build();
    REQUIRE(draws.size() == 2);
    const GpuMesh& ball = f.GetMesh(f.ball);
    CHECK(draws[0].data.instance == 1);
    CHECK(draws[0].data.material == f.IndexOf(f.blend));
    CHECK(draws[0].data.lod == ball.firstLod);
    CHECK(draws[0].firstIndex == ball.lods[0].firstIndex + 3); // Its second submesh.
    CHECK(draws[0].indexCount == 3);
    CHECK_FALSE(draws[0].isTwoSided);
    CHECK_FALSE(draws[0].isMirrored);
    CHECK(draws[1].data.instance == 2);
    CHECK(draws[1].data.material == f.IndexOf(twoSided));
    CHECK(draws[1].firstIndex == f.GetMesh(f.box).lods[0].firstIndex);
    CHECK(draws[1].isTwoSided);
    CHECK(draws[1].isMirrored);
}

TEST_CASE("TranslucentDrawList: from the farthest to the nearest, and at the same distance as in the scene")
{
    TranslucentFixture f;
    for (const double z : {-3.0, -9.0, -5.0, -9.0, -5.0, -7.0})
    {
        f.Add(f.box, f.blend, f.opaque, {0.0, 0.0, z});
    }
    CHECK(f.GetOrder() == Order{1, 3, 5, 2, 4, 0});
    // From the other side.
    f.scene.camera->position.z = -12.0;
    f.scene.camera->rotation = glm::angleAxis(std::numbers::pi, glm::dvec3(0.0, 1.0, 0.0));
    f.view.isFrustumCulling = false;
    CHECK(f.GetOrder() == Order{0, 2, 4, 5, 1, 3});
    float previous = 1.0e9f;
    for (const TranslucentDraw& draw : f.list.GetDraws())
    {
        CHECK(draw.distance <= previous);
        previous = draw.distance;
    }
}

TEST_CASE("TranslucentDrawList: the frustum and the level of detail of CpuCulling")
{
    TranslucentFixture f;
    f.Add(f.box, f.blend, f.blend, {0.0, 0.0, 5.0}); // Behind.
    f.Add(f.box, f.blend, f.blend, {0.0, 0.0, -10.0});
    CHECK(f.GetOrder() == Order{1, 1});
    f.view.isFrustumCulling = false;
    CHECK(f.GetOrder().size() == 4);

    const GpuMesh& mesh = f.GetMesh(f.box);
    f.view.isFrustumCulling = true;
    f.view.forcedLod = 1; // It only has the first submesh.
    REQUIRE(f.Build().size() == 1);
    CHECK(f.list.GetDraws()[0].data.lod == mesh.firstLod + 1);
    CHECK(f.list.GetDraws()[0].firstIndex == mesh.lods[1].firstIndex);
    // By its error, of 0.5 m.
    f.view.forcedLod = -1;
    f.view.errorScale = 1.0f;
    CHECK(f.Build().size() == 1);
    f.view.errorScale = 1000.0f;
    CHECK(f.Build().size() == 2);
}
