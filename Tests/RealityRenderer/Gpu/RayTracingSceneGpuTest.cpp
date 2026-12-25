// The acceleration structures of a scene: what the rays hit, what the renderer counts, and that the image is the same
// with and without them.
#include "../../RealityCore/TestAssets.h"
#include "../../RealityRHI/Gpu/RayTracingTestScene.h"
#include "../../RealityRHI/Gpu/ValidatedDevice.h"
#include "../CoreMaterials.h"
#include "RendererFixture.h"

#include "GpuScene/GpuScene.h"
#include "RayTracing/RayTracingMeshes.h"
#include "RayTracing/RayTracingScene.h"
#include "RendererContext.h"
#include "Resources/SceneResources.h"

#include <RealityCore/Formats/MeshSection.h>
#include <RealityCore/Formats/MeshVertexPosition.h>
#include <RealityRHI/RayTracing/BlasPoolStats.h>
#include <RealityRHI/RayTracing/RayTracingSupport.h>
#include <RealityRenderCore/Bindings/BindingSetCache.h>
#include <RealityRenderCore/RDG/RdgPassContext.h>
#include <RealityRenderer/Scene/RelativeScene.h>

#include <doctest/doctest.h>

#include <array>
#include <cstdint>
#include <memory>
#include <string>
#include <utility>
#include <vector>

using namespace reality;
using core::AssetId;
using renderer::SceneDebugView;

namespace
{

constexpr const char* kEnabled = "r.RayTracing.Enabled";
constexpr const char* kDisabledFeatures = "r.Device.DisabledFeatures";

// Of Shaders/Test/RayTracingSceneTest.hlsl.
constexpr std::uint32_t kInstanceMask = 0xFFF;
constexpr std::uint32_t kGeometryOne = 1u << 12;
constexpr std::uint32_t kCandidate = 1u << 16;
constexpr std::uint32_t kFront = 1u << 17;
constexpr std::uint32_t kPrimitiveOne = 1u << 24;

template <typename Test>
void RunWithRayTracing(Test&& test)
{
    const ScopedCVar enabled(kEnabled, true);
    RunValidated([&](rhi::Device& device) {
        if (!rhi::RayTracingSupport::IsEnabled(device.GetCaps()))
        {
            MESSAGE("SKIPPED: no ray tracing on this device");
            return;
        }
        test(device);
    });
}

// LOD 0: the triangle (0, -1), (0, 1), (-1, 0), counterclockwise from +Z, with the first material; and
// (1, 0), (0, -1), (0, 1), clockwise, with the second one.
std::vector<std::byte> BuildTwoSubmeshes()
{
    AssetImage image = TestMesh().MakeImage();
    const std::vector<core::MeshVertexPosition> positions{
        {{0.0f, -1.0f, 0.0f}}, {{0.0f, 1.0f, 0.0f}}, {{-1.0f, 0.0f, 0.0f}}, {{1.0f, 0.0f, 0.0f}}};
    image.SetArray(core::MeshSection::Positions, positions, 0);
    return TestMesh::Build(image);
}

// The parts of the renderer that build the structures, traced by a shader of the tests.
struct TraceFixture : SceneFixture
{
    explicit TraceFixture(rhi::Device& usedDevice)
        : SceneFixture(usedDevice)
        , bindingSets(usedDevice)
        , context{usedDevice, pipelines, *tables, samplers, bindingSets, true}
        , resources(renderer::SceneResources::Create(context, materials.registry, *materials.programs, materials.generated))
        , gpuScene(renderer::GpuScene::Create(context))
        , blas(renderer::RayTracingMeshes::Create(context))
        , rayTracing(blas ? renderer::RayTracingScene::Create(context, *blas) : nullptr)
        , tracer(usedDevice, "RayTracingSceneTest")
        , readback(usedDevice)
    {
        REQUIRE(resources);
        REQUIRE(gpuScene);
        REQUIRE(rayTracing);
    }

    RayHits Trace()
    {
        readback.Reset();
        std::vector<std::vector<std::byte>> readbacks;
        RunFrame(
            [&] {
                CHECK(resources->Apply(scene.assets));
                if (!scene.assets.loadedMeshes.empty() || !scene.assets.releasedMeshes.empty()
                    || !scene.assets.loadedMaterials.empty())
                {
                    gpuScene->Invalidate();
                }
                blas->ApplyAssets(scene.assets, resources->GetMeshes());
                scene.assets.Clear();
            },
            [&](rendercore::RenderGraph& frame) {
                REQUIRE(relative.Build(scene));
                gpuScene->Update(scene, relative, *resources, false);
                const rendercore::RdgAccelStructId tlas = rayTracing->AddBuildPass(frame, scene, *gpuScene);
                REQUIRE(tlas != rendercore::RdgAccelStructId::Invalid);
                const auto hits = frame.ImportBuffer("Hits", tracer.GetHits());
                frame.AddPass("Trace", rendercore::RdgPassKind::Compute)
                    .Read(tlas)
                    .Write(hits, rendercore::RdgAccess::Uav, rendercore::RdgLoad::Discard)
                    .Execute([this, tlas](const rendercore::RdgPassContext& pass) {
                        tracer.Dispatch(pass.GetCommandList(), pass.GetAccelStruct(tlas));
                    });
                frame.AddPass("CopyHits", rendercore::RdgPassKind::Copy)
                    .Read(hits, rendercore::RdgAccess::CopyRead)
                    .Flags(rendercore::RdgPassFlags::NeverCull)
                    .Execute([this](const rendercore::RdgPassContext& pass) {
                        REQUIRE(readback.Record(pass.GetCommandList(), tracer.GetHits()));
                    });
            },
            {}, readbacks);
        return ReadHits(device, readback);
    }

    // InstanceID() + 1 of the hits of a proxy.
    std::uint32_t IdOf(std::size_t proxy) const { return gpuScene->GetProxySlots()[proxy] + 1; }

    CoreMaterials materials;
    rendercore::BindingSetCache bindingSets;
    renderer::RendererContext context;
    std::unique_ptr<renderer::SceneResources> resources;
    std::unique_ptr<renderer::GpuScene> gpuScene;
    std::unique_ptr<renderer::RayTracingMeshes> blas;
    std::unique_ptr<renderer::RayTracingScene> rayTracing;
    renderer::RelativeScene relative;
    TestRayTracer tracer;
    rhi::BufferReadback readback;
};

template <typename Test>
void RunTraced(Test&& test)
{
    RunWithRayTracing([&](rhi::Device& device) {
        if (!device.GetCaps().Has(rhi::DeviceFeature::RayQuery))
        {
            MESSAGE("SKIPPED: no ray queries on this device");
            return;
        }
        TraceFixture f(device);
        test(f);
    });
}

// Opaque, masked, translucent, flat and mirrored objects, in view and out of it.
struct CountedScene
{
    explicit CountedScene(rhi::Device& device)
        : f(device)
        , box(f.AddMesh("Box", MeshSource::Box()))
        , waves(f.AddMesh("Waves", MeshSource::Waves(64)))
    {
        const AssetId opaque =
            f.AddMaterial("Opaque", MaterialBuilder().Parameter("BaseColorFactor", {0.8f, 0.3f, 0.2f, 1.0f}));
        const AssetId masked = f.AddMaterial("Masked", MaterialBuilder().Blend(core::MaterialBlendMode::Masked));
        const AssetId blend = f.AddMaterial("Blend", MaterialBuilder()
                                                         .Blend(core::MaterialBlendMode::Blend)
                                                         .Parameter("BaseColorFactor", {0.2f, 0.3f, 0.9f, 0.5f}));
        f.AddInstance(box, opaque, {-2.0, 0.0, -6.0});
        f.AddInstance(waves, masked, {2.0, 0.0, -6.0});
        f.AddInstance(box, blend, {0.0, 0.0, -4.0}); // Not in the TLAS.
        f.AddInstance(box, opaque, {0.0, 3.0, -7.0}).world.m_scale = glm::dvec3(1.0, 0.0, 1.0); // Neither.
        f.AddInstance(box, opaque, {0.0, -3.0, -7.0}).world.m_scale = glm::dvec3(-1.0, 1.0, 2.0);
        f.AddInstance(waves, opaque, {0.0, 0.0, 50.0}); // Behind the camera.
        renderer::DirectionalLightProxy& sun = f.scene.directionalLights.emplace_back();
        sun.direction = glm::normalize(glm::vec3(-0.3f, -1.0f, -0.5f));
        sun.illuminance = 3.0f;
    }

    // Some frames, with the camera and an object moving.
    std::vector<std::vector<std::byte>> RenderFrames()
    {
        std::vector<std::vector<std::byte>> images;
        for (int i = 0; i < 6; ++i)
        {
            f.scene.camera->position = {0.1 * i, 0.0, -0.05 * i};
            f.scene.meshes[0].world.m_position.y = 0.1 * i;
            images.push_back(f.RenderBytes(SceneDebugView::None));
        }
        return images;
    }

    const renderer::SceneRendererStats& GetStats() const { return f.sceneRenderer->GetStats(); }

    RendererFixture f;
    AssetId box;
    AssetId waves;
};

} // namespace

TEST_CASE("Ray tracing: the rays hit the objects where they are, also far from the origin and after compaction")
{
    RunTraced([](TraceFixture& f) {
        const glm::dvec3 eye(100000.25, 30.0, -20000.5);
        f.scene.camera->position = eye;
        const AssetId waves = f.AddMesh("Waves", MeshSource::Waves(64));
        const AssetId quad = f.AddMesh("Quad", MeshSource::Quad());
        const AssetId opaque = f.AddMaterial("Opaque", MaterialBuilder());
        const AssetId blend = f.AddMaterial("Blend", MaterialBuilder().Blend(core::MaterialBlendMode::Blend));
        f.AddInstance(waves, opaque, eye);
        f.AddInstance(quad, opaque, eye + glm::dvec3(5.0, 0.0, 0.0)).world.m_scale = glm::dvec3(-1.0, 1.0, 1.0);
        f.AddInstance(quad, blend, eye + glm::dvec3(10.0, 0.0, 0.0));
        f.AddInstance(quad, opaque, eye + glm::dvec3(15.0, 0.0, 0.0)).world.m_scale = glm::dvec3(0.0, 1.0, 1.0);

        const auto expect = [&](const RayHits& hits, const std::array<int, 4>& proxies) {
            for (std::size_t ray = 0; ray < hits.size(); ++ray)
            {
                CAPTURE(ray);
                const std::uint32_t id = proxies[ray] < 0 ? 0 : f.IdOf(static_cast<std::size_t>(proxies[ray]));
                CHECK((hits[ray] & kInstanceMask) == id);
                CHECK((hits[ray] & kCandidate) == 0);
                CHECK((hits[ray] & kFront) == (id == 0 ? 0 : kFront)); // Also the mirrored one.
            }
        };
        expect(f.Trace(), {0, 1, -1, -1});
        CHECK(f.rayTracing->GetInstanceCount() == 2);
        CHECK(f.blas->GetStats().count == 2);

        // The large one is copied, and its address changes, while nothing in the scene does.
        for (int i = 0; i < 4; ++i)
        {
            expect(f.Trace(), {0, 1, -1, -1});
        }
        CHECK(f.blas->GetStats().compactedCount >= 1);
        CHECK(f.blas->GetStats().pendingCompactionCount == 0);

        // Only the object moves, and then only the camera.
        f.scene.meshes[0].world.m_position = eye + glm::dvec3(15.0, 0.0, 0.0);
        expect(f.Trace(), {-1, 1, -1, 0});
        f.scene.camera->position = eye + glm::dvec3(5.0, 0.0, 0.0);
        expect(f.Trace(), {1, -1, 0, -1});

        // Another material, and the flat one gets its size back.
        f.scene.materials[f.scene.meshes[2].firstMaterial] = opaque;
        f.scene.meshes[3].world.m_scale = glm::dvec3(1.0);
        f.scene.meshes[3].world.m_position = eye + glm::dvec3(20.0, 0.0, 0.0);
        expect(f.Trace(), {1, 2, 0, 3});

        // The order of the proxies changes and one leaves.
        std::swap(f.scene.meshes[0], f.scene.meshes[3]);
        f.scene.meshes.pop_back();
        expect(f.Trace(), {1, 2, -1, 0});

        // Without its mesh there is nothing to hit. Then it comes back.
        f.scene.assets.releasedMeshes.push_back(quad);
        expect(f.Trace(), {-1, -1, -1, -1});
        CHECK(f.rayTracing->GetInstanceCount() == 0);
        CHECK(f.blas->GetStats().count == 1);
        f.AddMesh("Quad", MeshSource::Quad());
        expect(f.Trace(), {1, 2, -1, 0});

        // Released and loaded in the same frame, with another shape.
        f.scene.assets.releasedMeshes.push_back(quad);
        MeshSource far = MeshSource::Quad();
        for (MeshSource::Vertex& vertex : far.vertices)
        {
            vertex.position.x += 5.0f;
        }
        f.AddMesh("Quad", far);
        expect(f.Trace(), {-1, -1, 2, -1}); // The mirrored one goes to -5, and the other one to 20.
    });
}

TEST_CASE("Ray tracing: a hit finds the submesh, and only the objects without holes skip the shader")
{
    RunTraced([](TraceFixture& f) {
        const AssetId mesh = f.AddMesh("Two", BuildTwoSubmeshes());
        const AssetId opaque = f.AddMaterial("Opaque", MaterialBuilder());
        const AssetId masked = f.AddMaterial("Masked", MaterialBuilder().Blend(core::MaterialBlendMode::Masked));
        const AssetId blend = f.AddMaterial("Blend", MaterialBuilder().Blend(core::MaterialBlendMode::Blend));
        const auto add = [&](AssetId first, AssetId second, double x) {
            f.AddInstance(mesh, first, {x, 0.0, 0.0}).materialCount = 2;
            f.scene.materials.push_back(second);
        };
        add(opaque, opaque, 0.3); // Its first submesh, at local x = -0.3.
        add(opaque, opaque, 4.7); // The second one.
        add(opaque, masked, 10.3);
        add(blend, opaque, 14.7);
        const RayHits hits = f.Trace();
        CHECK(hits[0] == (f.IdOf(0) | kFront));
        CHECK(hits[1] == (f.IdOf(1) | kGeometryOne));
        CHECK(hits[2] == (f.IdOf(2) | kCandidate | kFront));
        CHECK(hits[3] == (f.IdOf(3) | kGeometryOne | kCandidate));
        CHECK(f.rayTracing->GetInstanceCount() == 4);

        // All of it blends.
        f.scene.materials[f.scene.meshes[3].firstMaterial + 1] = blend;
        CHECK(f.Trace()[3] == 0);
        CHECK(f.rayTracing->GetInstanceCount() == 3);

        // The triangles, in a quad.
        f.scene.meshes.resize(1);
        f.scene.meshes[0].mesh = f.AddMesh("Quad", MeshSource::Quad());
        f.scene.meshes[0].world.m_position.x = 0.5; // Local (-0.5, 0.013): the second one, above the diagonal.
        CHECK(f.Trace()[0] == (f.IdOf(0) | kFront | kPrimitiveOne));
    });
}

TEST_CASE("Ray tracing: the renderer counts the scene, and the image does not change")
{
    const ScopedCVar cascades("r.Shadows.RayTraced", false); // The only thing of the image that uses the rays.
    std::vector<std::vector<std::byte>> images[2];
    for (const bool isEnabled : {false, true})
    {
        const ScopedCVar enabled(kEnabled, isEnabled);
        RunValidated([&](rhi::Device& device) {
            const bool isOn = rhi::RayTracingSupport::IsEnabled(device.GetCaps());
            CHECK((isEnabled || !isOn));
            CountedScene scene(device);
            images[isEnabled ? 1 : 0] = scene.RenderFrames();
            CHECK(scene.GetStats().loadedMeshes == 2);
            CHECK(scene.GetStats().rayTracingMeshes == (isOn ? 2 : 0));
            CHECK(scene.GetStats().rayTracingInstances == (isOn ? 4 : 0));
            CHECK((scene.GetStats().rayTracingMeshMemory != 0) == isOn);

            scene.f.scene.assets.releasedMeshes.push_back(scene.waves);
            scene.f.RenderBytes(SceneDebugView::None);
            CHECK(scene.GetStats().rayTracingMeshes == (isOn ? 1 : 0));
            CHECK(scene.GetStats().rayTracingInstances == (isOn ? 2 : 0));

            // Of the views too.
            scene.f.RenderBytes(SceneDebugView::Normal);
            CHECK(scene.GetStats().rayTracingInstances == (isOn ? 2 : 0));
            scene.f.scene.meshes.clear();
            scene.f.RenderBytes(SceneDebugView::None);
            CHECK(scene.GetStats().rayTracingInstances == 0);
        });
    }
    CHECK((images[0] == images[1]));
}

TEST_CASE("Ray tracing: a device without it draws the same, and creates nothing")
{
    const ScopedCVar cascades("r.Shadows.RayTraced", false); // The only thing of the image that uses the rays.
    constexpr int kCount = 4;
    std::vector<std::vector<std::byte>> images[kCount];
    const char* const features[kCount] = {"", "AccelerationStructure", "RayTracingPipeline", "RayQuery"};
    const ScopedCVar enabled(kEnabled, true);
    for (int i = 0; i < kCount; ++i)
    {
        CAPTURE(i);
        const ScopedCVar disabled(kDisabledFeatures, std::string(features[i]));
        RunValidated([&](rhi::Device& device) {
            CHECK((i == 0 || !rhi::RayTracingSupport::IsEnabled(device.GetCaps())));
            CountedScene scene(device);
            images[i] = scene.RenderFrames();
            if (i != 0)
            {
                CHECK(scene.GetStats().rayTracingMeshes == 0);
                CHECK(scene.GetStats().rayTracingInstances == 0);
                CHECK(scene.GetStats().rayTracingMeshMemory == 0);
            }
        });
    }
    CHECK((images[0] == images[1]));
    CHECK((images[0] == images[2]));
    CHECK((images[0] == images[3]));
}
