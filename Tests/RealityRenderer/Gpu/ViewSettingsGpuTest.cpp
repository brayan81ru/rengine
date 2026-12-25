// SceneProxy::view: two scenes drawn in turns, whose objects have the same ids, and what replaces a CVar in a frame.
#include "../../RealityRHI/Gpu/ValidatedDevice.h"
#include "RendererFixture.h"

#include <RealityCore/CVar/CVarRegistry.h>
#include <RealityCore/CVar/ICVar.h>
#include <RealityRHI/RayTracing/RayTracingSupport.h>

#include <doctest/doctest.h>

#include <glm/gtc/quaternion.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <utility>
#include <vector>

using namespace reality;
using renderer::SceneDebugView;

namespace
{

constexpr int kFrames = 12;

// A floor and a square over it that casts its shadow, with a Sun and a lamp. The ids are the same for every offset.
renderer::SceneProxy MakeScene(const SceneFixture& fixture, core::AssetId quad, core::AssetId material, double offset,
                               std::uint64_t key)
{
    renderer::SceneProxy scene;
    scene.camera = fixture.scene.camera;
    scene.view.key = key;
    scene.materials.push_back(material);
    const glm::dquat flat = glm::angleAxis(-glm::half_pi<double>(), glm::dvec3(1.0, 0.0, 0.0));
    for (const bool isFloor : {true, false})
    {
        renderer::MeshProxy& proxy = scene.meshes.emplace_back();
        proxy.mesh = quad;
        proxy.materialCount = 1;
        proxy.localBounds = core::Aabb(glm::vec3(-1.0f), glm::vec3(1.0f));
        proxy.world.m_position = isFloor ? glm::dvec3(0.0, -2.0, -4.0) : glm::dvec3(offset, -1.0, -4.0);
        proxy.world.m_rotation = flat;
        proxy.world.m_scale = glm::dvec3(isFloor ? 8.0 : 1.0);
        proxy.objectId = isFloor ? 1 : 2;
    }
    renderer::DirectionalLightProxy sun;
    sun.direction = glm::normalize(glm::vec3(-0.4f, -1.0f, -0.2f));
    sun.illuminance = 1.0f;
    sun.angularRadius = 0.02f;
    scene.directionalLights.push_back(sun);
    renderer::PunctualLightProxy& lamp = scene.punctualLights.emplace_back();
    lamp.position = {-offset, 1.0, -4.0};
    lamp.range = 10.0f;
    lamp.intensity = 5.0f;
    lamp.isMovable = false;
    lamp.objectId = 1;
    return scene;
}

using Images = std::vector<std::vector<std::byte>>;

Images Draw(RendererFixture& fixture, const renderer::SceneProxy& scene, SceneDebugView view)
{
    renderer::SceneAssetUpdates assets = std::move(fixture.scene.assets);
    fixture.scene = scene;
    fixture.scene.assets = std::move(assets);
    Images images;
    for (int i = 0; i < kFrames; ++i)
    {
        images.push_back(fixture.RenderBytes(view));
    }
    return images;
}

void CheckTurns(rhi::Device& device, SceneDebugView view, bool isTraced)
{
    CAPTURE(static_cast<int>(view));
    CAPTURE(isTraced);
    // Every frame of a renderer that has drawn nothing else, for each scene.
    std::array<Images, 2> clean;
    std::array<Images, 2> turns;
    Images mixed;
    for (std::size_t first = 0; first < 2; ++first)
    {
        RendererFixture f(device, nvrhi::Format::RGBA8_UNORM, 128, 128);
        const core::AssetId material = f.AddMaterial("White", MaterialBuilder());
        const core::AssetId quad = f.AddMesh("Quad", MeshSource::Quad());
        const std::array<renderer::SceneProxy, 2> scenes{MakeScene(f, quad, material, -1.0, 7),
                                                         MakeScene(f, quad, material, 1.0, 8)};
        clean[first] = Draw(f, scenes[first], view);
        CHECK(f.sceneRenderer->GetStats().isSunShadowRayTraced == isTraced);
        turns[1 - first] = Draw(f, scenes[1 - first], view);
        CHECK(Draw(f, scenes[first], view) == clean[first]);
        if (first == 0)
        {
            renderer::SceneProxy sameKey = scenes[1];
            sameKey.view.key = scenes[0].view.key;
            mixed = Draw(f, sameKey, view);
        }
    }
    CHECK(turns[0] == clean[0]);
    CHECK(turns[1] == clean[1]);
    CHECK(clean[0].back() != clean[1].back());
    CHECK(mixed != clean[1]); // Without the key something of the other scene is seen: the test would notice it.
}

} // namespace

TEST_CASE("View settings: two scenes in turns, with the same ids, look as from a clean start")
{
    const ScopedCVar enabled("r.RayTracing.Enabled", true);
    RunValidated([](rhi::Device& device) {
        const ScopedCVar jitter("r.TemporalJitter.Samples", std::int32_t{8});
        CheckTurns(device, SceneDebugView::Velocity, false);
        if (rhi::RayTracingSupport::IsEnabled(device.GetCaps()))
        {
            CheckTurns(device, SceneDebugView::None, true);
        }
        else
        {
            MESSAGE("SKIPPED: no ray tracing on this device");
        }
        const ScopedCVar rayTraced("r.Shadows.RayTraced", false);
        CheckTurns(device, SceneDebugView::None, false);
    });
}

TEST_CASE("View settings: the level of detail and the debug view of a frame are those of the CVars, which do not change")
{
    RunValidated([](rhi::Device& device) {
        RendererFixture f(device, nvrhi::Format::RGBA8_UNORM, 64, 64);
        MeshSource small = MeshSource::Quad();
        for (MeshSource::Vertex& vertex : small.vertices)
        {
            vertex.position *= 0.5f;
        }
        const std::array<MeshSource, 2> lods{MeshSource::Quad(), small};
        const std::array<float, 2> errors{0.0f, 100.0f};
        const core::AssetId material =
            f.AddMaterial("Red", MaterialBuilder().Parameter("BaseColorFactor", {1.0f, 0.0f, 0.0f, 1.0f}));
        f.AddInstance(f.AddMesh("Lods", MeshSource::Build(lods, errors)), material, {0.0, 0.0, -2.0});

        const std::vector<std::byte> byError = f.RenderBytes(SceneDebugView::BaseColor);
        std::vector<std::byte> second;
        {
            const ScopedCVar lod("r.Mesh.Lod", std::int32_t{1});
            second = f.RenderBytes(SceneDebugView::BaseColor);
        }
        CHECK(second != byError);
        f.scene.view.forcedLod = 1;
        CHECK(f.RenderBytes(SceneDebugView::BaseColor) == second);
        f.scene.view.forcedLod = 7; // Limited to those that it has.
        CHECK(f.RenderBytes(SceneDebugView::BaseColor) == second);
        const core::ICVar* const variable = core::CVarRegistry::Get().Find("r.Mesh.Lod");
        REQUIRE(variable != nullptr);
        CHECK(variable->GetValue() == core::CVarValue(std::int32_t{-1}));
        {
            const ScopedCVar lod("r.Mesh.Lod", std::int32_t{1});
            f.scene.view.forcedLod = -1;
            CHECK(f.RenderBytes(SceneDebugView::BaseColor) == byError);
        }
        f.scene.view.forcedLod.reset();

        f.scene.view.debugView = SceneDebugView::BaseColor;
        CHECK(f.RenderBytes(SceneDebugView::None) == byError);
        f.scene.view.debugView = SceneDebugView::None;
        CHECK(f.RenderBytes(SceneDebugView::BaseColor) != byError);
    });
}
