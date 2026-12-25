#include "GpuSceneFixture.h"

#include "../RealityCore/AllocationCounter.h"
#include "../RealityCore/ScopedAssertRecorder.h"

#include <RealityRenderCore/RDG/RenderGraph.h>

#include <doctest/doctest.h>

#include <glm/gtc/quaternion.hpp>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <random>
#include <set>
#include <utility>

using namespace reality::core;
using namespace reality::renderer;

namespace
{

glm::vec3 Transform(const glm::vec4 (&rows)[3], const glm::vec3& v)
{
    return {glm::dot(glm::vec3(rows[0]), v), glm::dot(glm::vec3(rows[1]), v), glm::dot(glm::vec3(rows[2]), v)};
}

// Bytes of a slot, to know whether they change. The struct has no padding.
std::vector<std::byte> GetBytes(const GpuScene& scene)
{
    std::vector<std::byte> bytes;
    for (const std::span<const std::byte> part : {std::as_bytes(scene.GetInstances()), std::as_bytes(scene.GetDraws())})
    {
        bytes.insert(bytes.end(), part.begin(), part.end());
    }
    return bytes;
}

} // namespace

TEST_CASE("GpuScene: matrices, also mirrored and with scales of zero")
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
        GpuSceneFixture f;
        MeshProxy& proxy = f.Add(f.box, f.opaque, f.opaque);
        proxy.world.m_scale = test.scale;
        proxy.world.m_rotation = glm::angleAxis(0.7, glm::normalize(glm::dvec3(1.0, 2.0, -0.5)));
        f.Update();
        const GpuInstanceData& instance = f.GetInstance(0);
        const glm::vec4& translation = f.gpuScene->GetTranslations()[f.gpuScene->GetProxySlots()[0]];
        CHECK(instance.orientation == (test.isMirrored ? -1.0f : 1.0f));
        CHECK(f.gpuScene->GetDraws()[instance.firstDraw].bucket == (test.isMirrored ? 9u : 8u));
        CHECK(translation.w == 0.0f);
        const double largest = std::max({std::abs(test.scale.x), std::abs(test.scale.y), std::abs(test.scale.z)});
        CHECK(instance.maxScale == doctest::Approx(largest));

        const glm::vec3 point(0.25f, -0.5f, 0.75f);
        const glm::dvec3 expected = proxy.world.TransformPoint(glm::dvec3(point));
        const glm::vec3 value = Transform(instance.localToWorld, point) + glm::vec3(translation);
        CHECK(glm::length(glm::dvec3(value) - expected) < 1.0e-5);

        // The normal of the plane of two transformed directions, on the same side as in the mesh.
        const glm::vec3 a = glm::normalize(glm::vec3(1.0f, 0.5f, 0.0f));
        const glm::vec3 b = glm::normalize(glm::vec3(0.0f, 1.0f, test.scale.z == 0.0 ? 0.0f : 0.5f));
        const glm::vec3 local = glm::normalize(glm::cross(a, b));
        const glm::vec3 normal = glm::normalize(Transform(instance.normalToWorld, local) * instance.orientation);
        CHECK(std::abs(glm::dot(normal, glm::normalize(Transform(instance.localToWorld, a)))) < 1.0e-5f);
        CHECK(std::abs(glm::dot(normal, glm::normalize(Transform(instance.localToWorld, b)))) < 1.0e-5f);
        if (test.scale.z != 0.0)
        {
            CHECK(glm::dot(normal, Transform(instance.localToWorld, local)) > 0.0f);
        }
    }
}

TEST_CASE("GpuScene: only what changes is different")
{
    GpuSceneFixture f;
    for (int i = 0; i < 20; ++i)
    {
        f.Add(i % 2 == 0 ? f.box : f.ball, f.opaque, f.masked, {0.1 * i, 0.0, -5.0});
    }
    f.Update();
    const std::vector<std::byte> before = GetBytes(*f.gpuScene);
    const std::vector<glm::vec4> translations(f.gpuScene->GetTranslations().begin(),
                                              f.gpuScene->GetTranslations().end());

    // The camera moves: only the translations.
    f.scene.camera->position.x += 1.0;
    f.Update();
    CHECK(GetBytes(*f.gpuScene) == before);
    for (std::size_t i = 0; i < translations.size(); ++i)
    {
        CHECK(f.gpuScene->GetTranslations()[i].x == doctest::Approx(translations[i].x - 1.0f));
    }

    // The place of the materials in the scene, the order of the meshes and a refresh are not a change either.
    std::ranges::reverse(f.scene.meshes);
    f.scene.materials.insert(f.scene.materials.begin(), f.masked);
    for (MeshProxy& mesh : f.scene.meshes)
    {
        ++mesh.firstMaterial;
    }
    f.gpuScene->Invalidate();
    f.Update();
    CHECK(GetBytes(*f.gpuScene) == before);
    CHECK(f.gpuScene->GetProxySlots()[0] == 19);

    // One material of one object.
    f.scene.materials[f.scene.meshes[3].firstMaterial] = f.twoSided;
    f.Update();
    const GpuInstanceData& changed = f.GetInstance(3);
    CHECK(f.gpuScene->GetDraws()[changed.firstDraw].material == f.IndexOf(f.twoSided));
    CHECK(f.gpuScene->GetDraws()[changed.firstDraw].bucket == 10);
    CHECK(f.gpuScene->GetDraws()[changed.firstDraw + 1].material == f.IndexOf(f.masked));
    CHECK(f.gpuScene->GetDraws()[changed.firstDraw + 1].bucket == 12);

    // Selected and mirrored.
    f.scene.meshes[4].isSelected = true;
    f.scene.meshes[4].world.m_scale.x = -1.0;
    f.Update();
    CHECK(f.GetInstance(4).flags
          == (GpuInstanceData::kFlagActive | GpuInstanceData::kFlagSelected | GpuInstanceData::kFlagMovableCaster
              | GpuInstanceData::kFlagCaster));
    CHECK(f.GetInstance(4).orientation == -1.0f);
    CHECK(f.gpuScene->GetDraws()[f.GetInstance(4).firstDraw].bucket == 9);
}

TEST_CASE("GpuScene: what casts shadows, and what changes of the static ones")
{
    constexpr std::uint32_t kCasters = GpuInstanceData::kFlagStaticCaster | GpuInstanceData::kFlagMovableCaster;
    GpuSceneFixture f;
    f.Add(f.box, f.opaque, f.opaque, {10.0, 0.0, 0.0}).isMovable = false;
    f.Add(f.box, f.blend, f.masked, {20.0, 0.0, 0.0});
    f.Add(f.box, f.opaque, f.opaque).isCastingShadows = false;
    f.Add(f.box, f.blend, f.blend).isMovable = false; // It casts none.
    // The spheres of a frame, as their x.
    const auto update = [&f] {
        f.Update();
        std::vector<double> places;
        for (const StaticCasterChanges::Sphere& sphere : f.gpuScene->GetStaticCasterChanges().spheres)
        {
            CHECK(sphere.radius == doctest::Approx(std::sqrt(0.75)));
            places.push_back(sphere.center.x);
        }
        return places;
    };
    const auto getFlags = [&f](std::size_t proxy) { return f.GetInstance(proxy).flags & kCasters; };
    f.Update();
    CHECK(f.gpuScene->GetStaticCasterChanges().isEverything); // The assets have arrived.
    CHECK(getFlags(0) == GpuInstanceData::kFlagStaticCaster);
    CHECK(getFlags(1) == GpuInstanceData::kFlagMovableCaster);
    CHECK(getFlags(2) == 0);
    CHECK(getFlags(3) == 0);

    CHECK(update().empty());
    CHECK_FALSE(f.gpuScene->GetStaticCasterChanges().isEverything);

    // The camera, the selection and what moves are not a change.
    f.scene.camera->position.x += 3.0;
    f.scene.meshes[0].isSelected = true;
    f.scene.meshes[1].world.m_position.x = 21.0;
    f.scene.meshes[3].world.m_position.x = 5.0;
    CHECK(update().empty());

    // Where it was and where it is.
    f.scene.meshes[0].world.m_position.x = 11.0;
    CHECK(update() == std::vector<double>{10.0, 11.0});
    f.scene.meshes[0].world.m_rotation = glm::angleAxis(0.5, glm::dvec3(0.0, 1.0, 0.0));
    CHECK(update() == std::vector<double>{11.0, 11.0});
    f.scene.materials[f.scene.meshes[0].firstMaterial] = f.masked;
    CHECK(update() == std::vector<double>{11.0, 11.0});
    f.scene.meshes[0].isMovable = true;
    CHECK(update() == std::vector<double>{11.0});
    CHECK(getFlags(0) == GpuInstanceData::kFlagMovableCaster);
    f.scene.meshes[1].isMovable = false;
    CHECK(update() == std::vector<double>{21.0});
    f.scene.meshes[1].isCastingShadows = false;
    CHECK(update() == std::vector<double>{21.0});
    CHECK(getFlags(1) == 0);
    f.scene.meshes[1].isCastingShadows = true;
    CHECK(update() == std::vector<double>{21.0});
    f.scene.meshes.erase(f.scene.meshes.begin() + 1);
    CHECK(update() == std::vector<double>{21.0});
    CHECK(update().empty());

    for (std::size_t i = 0; i <= StaticCasterChanges::kMaxSpheres; ++i)
    {
        f.Add(f.box, f.opaque, f.opaque).isMovable = false;
    }
    f.Update();
    CHECK(f.gpuScene->GetStaticCasterChanges().isEverything);
    f.Update();
    CHECK_FALSE(f.gpuScene->GetStaticCasterChanges().isEverything);
    f.gpuScene->Invalidate();
    f.Update();
    CHECK(f.gpuScene->GetStaticCasterChanges().isEverything);
}

TEST_CASE("GpuScene: a still scene allocates nothing")
{
    GpuSceneFixture f;
    for (int i = 0; i < 200; ++i)
    {
        f.Add(i % 3 == 0 ? f.ball : f.box, i % 2 == 0 ? f.opaque : f.masked, i % 5 == 0 ? f.twoSided : f.opaque);
    }
    f.Update();
    const std::size_t before = AllocationCounter::GetCount();
    for (int frame = 0; frame < 20; ++frame)
    {
        f.gpuScene->Update(f.scene, f.relative, *f.resources, false);
        f.culling->Run(f.scene, *f.gpuScene, f.resources->GetMeshes(), f.view);
    }
    CHECK(AllocationCounter::GetCount() == before);
    CHECK(f.GetDraws().size() == 400);
}

TEST_CASE("GpuScene: two meshes with the same id are an error, and only the first one is drawn")
{
    GpuSceneFixture f;
    f.Add(f.box, f.opaque, f.opaque);
    f.Add(f.ball, f.masked, f.masked).objectId = f.scene.meshes[0].objectId;
    const ScopedAssertRecorder asserts;
    f.Update();
    CHECK(asserts.GetCount() == 1);
    CHECK(f.gpuScene->GetProxySlots()[1] == GpuScene::kNoSlot);
    CHECK(f.GetDraws().size() == 2);
    CHECK(f.GetDraws()[0].material == f.IndexOf(f.opaque));
}

TEST_CASE("GpuScene: a mesh that leaves the GPU, and another one that comes")
{
    GpuSceneFixture f;
    f.Add(f.box, f.opaque, f.opaque);
    f.Add(f.ball, f.opaque, f.opaque);
    f.Update();
    CHECK(f.GetDraws().size() == 4);
    f.scene.assets.releasedMeshes.push_back(f.box);
    f.Update();
    CHECK(f.gpuScene->GetProxySlots()[0] == GpuScene::kNoSlot);
    CHECK(f.gpuScene->GetInstances()[0].flags == 0);
    CHECK(f.GetDraws().size() == 2);

    // In the place of the first one, with another number of submeshes.
    TestMesh single;
    single.lods = {MeshLod{4, 3, 0, 1, 0.0f}};
    single.submeshes.resize(1);
    f.box = f.AddMesh("Box", single);
    f.Update();
    CHECK(f.gpuScene->GetProxySlots()[0] == 0);
    CHECK(f.GetDraws().size() == 3);
    CHECK(f.gpuScene->GetBatches().GetCommands().size() == 1 + 3);
    CHECK(f.GetInstance(0).mesh == f.GetMesh(f.box).index);
}

TEST_CASE("GpuScene: objects come and go, and each one is where its proxy says")
{
    GpuSceneFixture f;
    std::mt19937 random(11);
    const std::vector<AssetId> materials{f.opaque, f.masked, f.twoSided, f.blend, AssetId{}};
    std::vector<MeshProxy> objects;
    std::vector<std::pair<AssetId, AssetId>> objectMaterials;
    std::size_t largest = 0;
    for (int frame = 0; frame < 60; ++frame)
    {
        const std::size_t target = random() % 2500; // More than the initial capacity.
        largest = std::max(largest, target);
        while (objects.size() > target)
        {
            const std::size_t index = random() % objects.size();
            objects.erase(objects.begin() + static_cast<std::ptrdiff_t>(index));
            objectMaterials.erase(objectMaterials.begin() + static_cast<std::ptrdiff_t>(index));
        }
        f.scene.meshes.clear();
        f.scene.materials.clear();
        for (std::size_t i = 0; i < target; ++i)
        {
            if (i == objects.size())
            {
                const auto pick = [&] { return materials[random() % materials.size()]; };
                objectMaterials.emplace_back(pick(), pick());
                objects.push_back(f.Add(random() % 2 == 0 ? f.box : f.ball, objectMaterials[i].first,
                                        objectMaterials[i].second, {static_cast<double>(random() % 100), 0.0, -5.0}));
                objects[i].world.m_scale.x = random() % 3 == 0 ? -1.0 : 1.0;
                f.scene.meshes.back() = objects[i];
                continue;
            }
            const std::uint64_t id = objects[i].objectId;
            MeshProxy& proxy = f.Add(objects[i].mesh, objectMaterials[i].first, objectMaterials[i].second,
                                     objects[i].world.m_position);
            proxy.world = objects[i].world;
            proxy.objectId = id;
        }
        f.view.isFrustumCulling = false;
        f.Update();

        std::set<std::uint32_t> slots;
        std::uint32_t wrong = 0;
        std::size_t expectedDraws = 0;
        for (std::size_t i = 0; i < target; ++i)
        {
            const std::uint32_t slot = f.gpuScene->GetProxySlots()[i];
            slots.insert(slot);
            const GpuInstanceData& instance = f.gpuScene->GetInstances()[slot];
            wrong += f.gpuScene->GetTranslations()[slot].x != static_cast<float>(objects[i].world.m_position.x) ? 1u : 0u;
            wrong += instance.mesh != f.GetMesh(objects[i].mesh).index ? 1u : 0u;
            const auto& [first, second] = objectMaterials[i];
            for (const auto& [offset, material] : {std::pair{0u, first}, std::pair{1u, second}, std::pair{2u, first}})
            {
                const InstanceDrawData& draw = f.gpuScene->GetDraws()[instance.firstDraw + offset];
                wrong += draw.material != f.IndexOf(material) ? 1u : 0u;
                // Also those that blend. LOD 1 has the third one.
                const GpuMesh& mesh = f.GetMesh(objects[i].mesh);
                const std::uint32_t firstIndex = offset < 2 ? mesh.lods[0].firstIndex + 3 * offset : mesh.lods[1].firstIndex;
                wrong += draw.firstIndex != firstIndex ? 1u : 0u;
                const bool isBlend = material.m_value == f.blend.m_value;
                wrong += (draw.batch == InstanceDrawData::kNotOpaque) != isBlend ? 1u : 0u;
                expectedDraws += offset < 2 && !isBlend ? 1u : 0u;
            }
        }
        const auto active = std::ranges::count_if(f.gpuScene->GetInstances(), [](const GpuInstanceData& instance) {
            return (instance.flags & GpuInstanceData::kFlagActive) != 0;
        });
        CHECK(wrong == 0);
        CHECK(slots.size() == target);
        CHECK(static_cast<std::size_t>(active) == target);
        CHECK(f.gpuScene->GetSlotCount() <= f.gpuScene->GetInstances().size());
        CHECK(f.GetDraws().size() == expectedDraws);
        // 2 meshes, 3 submeshes with their LODs and 6 variants at most: masked and two-sided are different materials.
        CHECK(f.gpuScene->GetBatches().GetCommands().size() <= 2 * 3 * 6);
    }
    CHECK(largest > 2000);
    // The slots are used again: a few more than those of the largest frame.
    CHECK(f.gpuScene->GetInstances().size() < largest * 2);
}

TEST_CASE("GpuScene: everything is sent at first, and the buffers grow")
{
    GpuSceneFixture f;
    for (int i = 0; i < 3000; ++i)
    {
        f.Add(f.box, f.opaque, f.opaque);
    }
    f.Update();
    reality::rendercore::RenderGraph graph;
    const SceneBufferIds ids = f.gpuScene->AddUploadPass(graph);
    CHECK(ids.IsValid());
    CHECK(graph.GetPasses().size() == 4);
    CHECK(f.gpuScene->GetInstanceBuffer()->getDesc().byteSize == 4096 * sizeof(GpuInstanceData));
    CHECK(f.gpuScene->GetTranslationBuffer()->getDesc().byteSize == 4096 * sizeof(glm::vec4));
    CHECK(f.gpuScene->GetDrawBuffer()->getDesc().byteSize == 16384 * sizeof(InstanceDrawData));
    // Without a selection there are no draws of it, so nothing is sent.
    f.Update(f.view.ForSelection());
    CHECK(f.culling->AddUploadPasses(graph).commands == reality::rendercore::RdgBufferId::Invalid);
    f.Update();
    const InstanceDrawLists lists = f.culling->AddUploadPasses(graph);
    CHECK(lists.commands != reality::rendercore::RdgBufferId::Invalid);
    CHECK(lists.visibleDraws != reality::rendercore::RdgBufferId::Invalid);
}
