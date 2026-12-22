#include "Deferred/MeshDrawList.h"
#include "FakeRendererContext.h"
#include "MaterialBuilder.h"
#include "Resources/MaterialResources.h"
#include "Resources/MeshResources.h"
#include "Resources/TextureResources.h"

#include "../RealityCore/AllocationCounter.h"

#include <RealityCore/Assets/MaterialView.h>
#include <RealityCore/Assets/MeshView.h>
#include <RealityRenderer/Scene/RelativeScene.h>
#include <RealityRenderer/Scene/SceneProxy.h>

#include <doctest/doctest.h>

#include <glm/gtc/quaternion.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <vector>

using namespace reality::core;
using namespace reality::renderer;

namespace
{

constexpr AssetId kBox{1};
constexpr AssetId kBall{2};
constexpr AssetId kOpaque{10};
constexpr AssetId kMasked{11};
constexpr AssetId kTwoSided{12};
constexpr AssetId kBlend{13};

// Two meshes as TestMesh, whose LOD 0 has a submesh for each of its two materials and LOD 1 only the first one, and
// a material of each kind.
struct DrawFixture
{
    FakeRendererContext context;
    TextureResources textures{context.Get()};
    MaterialResources materials{context.Get()};
    MeshResources meshes{context.Get()};
    SceneProxy scene;
    RelativeScene relative;
    MeshDrawList list;

    explicit DrawFixture(bool isBallFirst = false)
    {
        LoadMesh(isBallFirst ? kBall : kBox);
        LoadMesh(isBallFirst ? kBox : kBall);
        LoadMaterial(kOpaque, MaterialBuilder());
        LoadMaterial(kMasked, MaterialBuilder().Blend(MaterialBlendMode::Masked));
        LoadMaterial(kTwoSided, MaterialBuilder().TwoSided());
        LoadMaterial(kBlend, MaterialBuilder().Blend(MaterialBlendMode::Blend));

        CameraProxy& camera = scene.camera.emplace();
        camera.projection = glm::mat4(0.0f);
        camera.projection[0][0] = camera.projection[1][1] = 1.0f;
        camera.projection[2][3] = -1.0f;
        camera.projection[3][2] = 0.1f;
        camera.extent = {64, 64};
    }

    void LoadMesh(AssetId id)
    {
        const AssetBuffer file = AssetImage::ToBuffer(TestMesh().Build());
        MeshView view;
        REQUIRE(MeshView::Open(file.GetBytes(), view) == AssetReadResult::Success);
        REQUIRE(meshes.Load(id, view, context.GetUploader()));
    }

    void LoadMaterial(AssetId id, const MaterialBuilder& builder)
    {
        const AssetBuffer file = AssetImage::ToBuffer(builder.Build());
        MaterialView view;
        REQUIRE(MaterialView::Open(file.GetBytes(), view) == AssetReadResult::Success);
        REQUIRE(materials.Load(id, view, textures));
    }

    MeshProxy& Add(AssetId mesh, AssetId first, AssetId second, const glm::dvec3& position = {0.0, 0.0, -5.0})
    {
        MeshProxy& proxy = scene.meshes.emplace_back();
        proxy.world.m_position = position;
        proxy.localBounds = Aabb(glm::vec3(-0.5f), glm::vec3(0.5f));
        proxy.mesh = mesh;
        proxy.firstMaterial = static_cast<std::uint32_t>(scene.materials.size());
        proxy.materialCount = 2;
        scene.materials.push_back(first);
        scene.materials.push_back(second);
        return proxy;
    }

    void Build(std::uint32_t lod = 0, bool isCulling = true)
    {
        REQUIRE(relative.Build(scene));
        list.Build(scene, relative, meshes, materials, lod, isCulling);
    }

    // Without what changes from run to run.
    std::vector<std::array<std::uint32_t, 4>> Describe() const
    {
        std::vector<std::array<std::uint32_t, 4>> result;
        for (const MeshDraw& draw : list.GetDraws())
        {
            result.push_back(
                {draw.variant.ToIndex(), draw.constants.instanceIndex, draw.constants.materialIndex, draw.firstIndex});
        }
        return result;
    }

    std::uint32_t IndexOf(AssetId material) const { return materials.Find(material).index; }
};

glm::vec3 Rotate(const glm::vec4 (&rows)[3], const glm::vec3& v)
{
    return {glm::dot(glm::vec3(rows[0]), v), glm::dot(glm::vec3(rows[1]), v), glm::dot(glm::vec3(rows[2]), v)};
}

} // namespace

TEST_CASE("MeshDrawList: order by variant, buffer, material and place, whatever the addresses are")
{
    const auto build = [](DrawFixture& f) {
        f.Add(kBall, kMasked, kTwoSided);
        f.Add(kBox, kTwoSided, kOpaque);
        f.Add(kBall, kOpaque, kOpaque);
        f.Add(kBox, kOpaque, AssetId{});
        f.Build();
    };
    DrawFixture first;
    build(first);
    const std::uint32_t opaque = first.IndexOf(kOpaque);
    const std::uint32_t masked = first.IndexOf(kMasked);
    const std::uint32_t twoSided = first.IndexOf(kTwoSided);
    // The ball appears first. Submeshes start at the indices 0 and 3.
    const std::vector<std::array<std::uint32_t, 4>> expected{
        {0, 2, opaque, 0}, {0, 2, opaque, 3}, {0, 3, 0, 3},        {0, 1, opaque, 3},
        {0, 3, opaque, 0}, {2, 0, twoSided, 3}, {2, 1, twoSided, 0}, {4, 0, masked, 0},
    };
    CHECK(first.Describe() == expected);

    // The buffers were created in another order.
    DrawFixture second(true);
    build(second);
    CHECK(second.Describe() == expected);
    for (int i = 0; i < 20; ++i)
    {
        second.Build();
        CHECK(second.Describe() == expected);
    }

    const MeshDraw& draw = first.list.GetDraws()[0];
    CHECK(draw.indexBuffer == first.meshes.Find(kBall)[0].indexBuffer.Get());
    CHECK(draw.indexFormat == nvrhi::Format::R16_UINT);
    CHECK(draw.indexCount == 3);
    const InstanceData& instance = first.list.GetInstances()[1];
    CHECK(instance.vertexBuffer == static_cast<std::uint32_t>(first.meshes.Find(kBox)[0].vertexBufferIndex));
    CHECK(instance.attributesOffset == 100);
    CHECK(instance.texCoords1Offset == InstanceData::kNoStream);
    CHECK(instance.colorsOffset == 200);
}

TEST_CASE("MeshDrawList: what is not loaded and what blends is left out")
{
    DrawFixture f;
    f.Add(AssetId{99}, kOpaque, kOpaque);
    f.Add(kBox, kBlend, kBlend);
    f.Add(kBox, kBlend, kOpaque);
    // Not one for each slot: the default material.
    f.Add(kBox, kOpaque, kOpaque).materialCount = 1;
    f.Build();
    CHECK(f.list.GetInstances().size() == 2);
    const std::uint32_t opaque = f.IndexOf(kOpaque);
    CHECK(f.Describe()
          == std::vector<std::array<std::uint32_t, 4>>{{0, 1, 0, 3}, {0, 0, opaque, 3}, {0, 1, opaque, 0}});
    CHECK(f.list.GetCulledCount() == 0);
}

TEST_CASE("MeshDrawList: culling")
{
    DrawFixture f;
    f.Add(kBox, kOpaque, kOpaque, {0.0, 0.0, 5.0}); // Behind.
    f.Add(kBox, kOpaque, kOpaque, {0.0, 0.0, -5.0});
    f.Add(kBox, kOpaque, kOpaque, {20.0, 0.0, -5.0});
    f.Add(kBox, kOpaque, kOpaque, {5.2, 0.0, -5.0}); // On the edge.
    f.Build();
    CHECK(f.list.GetCulledCount() == 2);
    CHECK(f.list.GetInstances().size() == 2);
    CHECK(f.list.GetDraws().size() == 4);
    f.Build(0, false);
    CHECK(f.list.GetCulledCount() == 0);
    CHECK(f.list.GetInstances().size() == 4);
}

TEST_CASE("MeshDrawList: the level of detail is limited to those of the mesh")
{
    DrawFixture f;
    f.Add(kBox, kOpaque, kMasked);
    for (const std::uint32_t lod : {1u, 2u, 0xFFFFFFFFu})
    {
        f.Build(lod);
        REQUIRE(f.list.GetDraws().size() == 1);
        CHECK(f.list.GetDraws()[0].indexBuffer == f.meshes.Find(kBox)[1].indexBuffer.Get());
        CHECK(f.list.GetDraws()[0].constants.materialIndex == f.IndexOf(kOpaque));
    }
    f.Build(0);
    CHECK(f.list.GetDraws().size() == 2);
}

TEST_CASE("MeshDrawList: matrices, also mirrored and with scales of zero")
{
    struct Case
    {
        glm::dvec3 scale;
        bool isMirrored;
    };
    for (const Case& test : {Case{{1.0, 2.0, 3.0}, false}, Case{{-1.0, 2.0, 3.0}, true}, Case{{-1.0, -2.0, 3.0}, false},
                             Case{{-1.0e-4, -1.0e-4, -1.0e-4}, true}, Case{{1.0, 1.0, 0.0}, false}})
    {
        CAPTURE(test.scale.x);
        CAPTURE(test.scale.z);
        DrawFixture f;
        MeshProxy& proxy = f.Add(kBox, kOpaque, kOpaque);
        proxy.world.m_scale = test.scale;
        proxy.world.m_rotation = glm::angleAxis(0.7, glm::normalize(glm::dvec3(1.0, 2.0, -0.5)));
        f.Build();
        REQUIRE(f.list.GetInstances().size() == 1);
        const InstanceData& instance = f.list.GetInstances()[0];
        CHECK(f.list.GetDraws()[0].variant.isMirrored == test.isMirrored);
        CHECK(instance.orientation == (test.isMirrored ? -1.0f : 1.0f));

        const glm::vec3 point(0.25f, -0.5f, 0.75f);
        const glm::dvec3 expected = proxy.world.TransformPoint(glm::dvec3(point));
        for (int row = 0; row < 3; ++row)
        {
            const float value = glm::dot(instance.localToRelative[row], glm::vec4(point, 1.0f));
            CHECK(std::abs(value - static_cast<float>(expected[row])) < 1.0e-5f);
        }

        // The normal of the plane of two transformed directions, on the same side as in the mesh.
        const glm::vec3 a = glm::normalize(glm::vec3(1.0f, 0.5f, 0.0f));
        const glm::vec3 b = glm::normalize(glm::vec3(0.0f, 1.0f, test.scale.z == 0.0 ? 0.0f : 0.5f));
        const glm::vec3 local = glm::normalize(glm::cross(a, b));
        const glm::vec3 normal = glm::normalize(Rotate(instance.normalToRelative, local) * instance.orientation);
        CHECK(std::abs(glm::dot(normal, glm::normalize(Rotate(instance.localToRelative, a)))) < 1.0e-5f);
        CHECK(std::abs(glm::dot(normal, glm::normalize(Rotate(instance.localToRelative, b)))) < 1.0e-5f);
        if (test.scale.z != 0.0)
        {
            CHECK(glm::dot(normal, Rotate(instance.localToRelative, local)) > 0.0f);
        }
    }
}

TEST_CASE("MeshDrawList: the selected draws are those of the selected meshes, in the same order")
{
    DrawFixture f;
    f.Add(kBall, kMasked, kTwoSided).isSelected = true;
    f.Add(kBox, kOpaque, kOpaque);
    f.Add(kBox, kTwoSided, kBlend).isSelected = true;
    f.Add(kBox, kOpaque, kOpaque, {0.0, 0.0, 5.0}).isSelected = true; // Culled.
    f.Build();
    std::vector<std::array<std::uint32_t, 2>> expected;
    for (const MeshDraw& draw : f.list.GetDraws())
    {
        if (draw.constants.instanceIndex != 1)
        {
            expected.push_back({draw.constants.instanceIndex, draw.firstIndex});
        }
    }
    std::vector<std::array<std::uint32_t, 2>> selected;
    for (const MeshDraw& draw : f.list.GetSelectedDraws())
    {
        selected.push_back({draw.constants.instanceIndex, draw.firstIndex});
    }
    CHECK(selected.size() == 3);
    CHECK(selected == expected);

    for (MeshProxy& mesh : f.scene.meshes)
    {
        mesh.isSelected = false;
    }
    f.Build();
    CHECK(f.list.GetSelectedDraws().empty());
}

TEST_CASE("MeshDrawList: building again allocates nothing")
{
    DrawFixture f;
    for (int i = 0; i < 200; ++i)
    {
        f.Add(i % 3 == 0 ? kBall : kBox, i % 2 == 0 ? kOpaque : kMasked, i % 5 == 0 ? kTwoSided : kOpaque).isSelected =
            i % 4 == 0;
    }
    f.Build();
    const std::size_t before = AllocationCounter::GetCount();
    for (int frame = 0; frame < 20; ++frame)
    {
        f.list.Build(f.scene, f.relative, f.meshes, f.materials, 0, true);
    }
    CHECK(AllocationCounter::GetCount() == before);
    CHECK(f.list.GetDraws().size() == 400);
}
