#include <RealityEngine/Camera/CameraComponent.h>
#include <RealityEngine/Camera/CameraOptics.h>
#include <RealityEngine/Environment/EnvironmentComponent.h>
#include <RealityEngine/Light/DirectionalLightComponent.h>
#include <RealityEngine/Light/PointLightComponent.h>
#include <RealityEngine/Light/SpotLightComponent.h>
#include <RealityEngine/RenderBridge/MeshComponent.h>
#include <RealityEngine/RenderBridge/SceneExtractor.h>
#include <RealityEngine/RenderBridge/SelectedComponent.h>
#include <RealityEngine/Scene/World.h>
#include <RealityRenderer/Scene/SceneProxy.h>

#include "AllocationCounter.h"
#include "SceneFixture.h"
#include "ScopedAssertRecorder.h"

#include <doctest/doctest.h>

#include <glm/gtc/quaternion.hpp>

#include <chrono>
#include <cstddef>
#include <limits>
#include <thread>
#include <vector>

using namespace reality::core;
using namespace reality::engine;
using reality::renderer::SceneProxy;
using reality::rhi::Extent2D;

namespace
{

struct ExtractorFixture : SceneFixture
{
    SceneExtractor extractor{loader};
    World world;
    SceneProxy proxy;
    Entity camera = AddEntity({1'000'000.0, 2.0, 3.0});

    ExtractorFixture() { world.GetRegistry().emplace<CameraComponent>(camera); }

    Entity AddEntity(const glm::dvec3& position = glm::dvec3(0.0))
    {
        const Entity entity = world.Create();
        TransformDesc desc;
        desc.m_local.m_position = position;
        REQUIRE(world.GetTransforms().Add(entity, desc) == TransformResult::Success);
        return entity;
    }

    Entity AddMesh(AssetId id)
    {
        const Entity entity = AddEntity();
        world.GetRegistry().emplace<MeshComponent>(entity).m_mesh = id;
        return entity;
    }

    void Extract(Extent2D extent = {1600, 900})
    {
        world.GetTransforms().Update();
        extractor.Extract(world, camera, extent, proxy);
    }

    // Extracts until the mesh, the material and its texture are announced.
    void Load()
    {
        Extract();
        const auto keptMesh = Wait<MeshView>(mesh);
        Extract();
        const auto keptMaterial = Wait<MaterialView>(material);
        const auto keptOther = Wait<MaterialView>(other);
        const auto keptGrid = Wait<MaterialView>(grid);
        const auto keptTexture = Wait<TextureView>(texture);
        Extract();
        Extract();
    }
};

} // namespace

TEST_CASE("SceneExtractor: the camera")
{
    ExtractorFixture f;
    f.Extract();
    REQUIRE(f.proxy.camera.has_value());
    const CameraComponent component;
    CHECK(f.proxy.camera->position == glm::dvec3(1'000'000.0, 2.0, 3.0));
    CHECK(f.proxy.camera->projection == CameraOptics::MakeProjection(component, 1600.0f / 900.0f));
    CHECK(f.proxy.camera->nearPlane == 0.1f);
    CHECK(f.proxy.camera->ev100 == CameraOptics::GetEv100(component));
    CHECK(f.proxy.camera->extent == Extent2D{1600, 900});

    f.Extract({0, 900});
    CHECK_FALSE(f.proxy.camera.has_value());
    f.Extract({1600, 0});
    CHECK_FALSE(f.proxy.camera.has_value());

    f.world.GetRegistry().remove<CameraComponent>(f.camera);
    f.Extract();
    CHECK_FALSE(f.proxy.camera.has_value());

    f.camera = f.world.Create(); // Without transform.
    f.world.GetRegistry().emplace<CameraComponent>(f.camera);
    f.Extract();
    CHECK_FALSE(f.proxy.camera.has_value());

    f.camera = kNullEntity;
    f.Extract();
    CHECK_FALSE(f.proxy.camera.has_value());
}

TEST_CASE("SceneExtractor: another view has its own progress, and nobody else waits for it")
{
    ExtractorFixture f;
    World other;
    const Entity entity = other.Create();
    REQUIRE(other.GetTransforms().Add(entity, TransformDesc{}) == TransformResult::Success);
    other.GetRegistry().emplace<MeshComponent>(entity).m_mesh = f.mesh;
    other.GetTransforms().Update();
    SceneProxy view;

    f.Extract();
    LoadProgress progress = f.extractor.ExtractView(other, view);
    CHECK(progress.m_total == 1); // Its materials are not known yet.
    CHECK(progress.m_pending == 1);
    CHECK(f.extractor.GetLoadProgress().m_total == 0);
    for (int i = 0; i < 5000 && progress.m_pending != 0; ++i)
    {
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
        f.Extract();
        progress = f.extractor.ExtractView(other, view);
        CHECK(view.assets.loadedMeshes.empty());
        CHECK(f.extractor.GetLoadProgress().m_total == 0); // Nor what its materials need.
    }
    CHECK(progress.m_pending == 0);
    CHECK(progress.m_failed == 0);
    CHECK(progress.m_total > 1);
    CHECK(view.meshes.size() == 1);
    CHECK_FALSE(view.camera.has_value());
    CHECK(f.proxy.meshes.empty());

    // The scene uses the same: from then on it is of both.
    f.AddMesh(f.mesh);
    f.Extract();
    CHECK(f.extractor.GetLoadProgress().m_total == progress.m_total);
    CHECK(f.extractor.ExtractView(World(), view).m_total == 0);

    other.GetRegistry().get<MeshComponent>(entity).m_mesh = AssetId::FromPath("Missing.rmesh");
    for (int i = 0; i < 5000 && progress.m_failed == 0; ++i)
    {
        f.Extract();
        progress = f.extractor.ExtractView(other, view);
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    CHECK(progress.m_failed == 1);
    CHECK(progress.m_pending == 0);
}

TEST_CASE("SceneExtractor: meshes, their materials by slot and the scale that mirrors")
{
    ExtractorFixture f;
    const Entity plain = f.AddMesh(f.mesh);
    const Entity replaced = f.AddMesh(f.mesh);
    f.world.GetRegistry().get<MeshComponent>(replaced).m_materials = {AssetId{}, f.other, f.other};
    WorldTransform mirrored;
    mirrored.m_position = glm::dvec3(5.0, 0.0, 0.0);
    mirrored.m_scale = glm::dvec3(-1.0, 2.0, 1.0);
    REQUIRE(f.world.GetTransforms().SetLocal(replaced, mirrored) == TransformResult::Success);
    f.AddMesh(AssetId{}); // None.
    f.world.GetRegistry().emplace<MeshComponent>(f.world.Create()).m_mesh = f.mesh; // Without transform.

    f.Extract();
    CHECK(f.proxy.meshes.empty()); // Loading.
    f.Load();

    REQUIRE(f.proxy.meshes.size() == 2);
    CHECK(f.proxy.materials.size() == 4);
    CHECK(f.proxy.meshes[0].objectId != f.proxy.meshes[1].objectId);
    for (const auto& mesh : f.proxy.meshes)
    {
        CHECK(mesh.mesh == f.mesh);
        CHECK(mesh.materialCount == 2);
        CHECK_FALSE(mesh.localBounds.IsEmpty());
        const bool isReplaced = mesh.objectId == static_cast<std::uint64_t>(replaced);
        CHECK((isReplaced || mesh.objectId == static_cast<std::uint64_t>(plain)));
        // Zero keeps the one of the mesh, and what is beyond its slots is ignored.
        CHECK(f.proxy.materials[mesh.firstMaterial] == f.material);
        CHECK(f.proxy.materials[mesh.firstMaterial + 1] == (isReplaced ? f.other : f.grid));
        CHECK(mesh.world.m_scale == (isReplaced ? mirrored.m_scale : glm::dvec3(1.0)));
        CHECK(mesh.world.m_position == (isReplaced ? mirrored.m_position : glm::dvec3(0.0)));
    }
}

TEST_CASE("SceneExtractor: what casts shadows, and what may move")
{
    ExtractorFixture f;
    const auto add = [&](Mobility mobility, bool isCasting) {
        const Entity entity = f.world.Create();
        TransformDesc desc;
        desc.m_mobility = mobility;
        REQUIRE(f.world.GetTransforms().Add(entity, desc) == TransformResult::Success);
        MeshComponent& mesh = f.world.GetRegistry().emplace<MeshComponent>(entity);
        mesh.m_mesh = f.mesh;
        mesh.m_castShadows = isCasting;
        return entity;
    };
    const Entity fixed = add(Mobility::Static, true);
    const Entity stationary = add(Mobility::Stationary, true);
    const Entity movable = add(Mobility::Movable, true);
    const Entity without = add(Mobility::Static, false);
    f.Load();
    REQUIRE(f.proxy.meshes.size() == 4);
    for (const auto& mesh : f.proxy.meshes)
    {
        CHECK(mesh.isCastingShadows == (mesh.objectId != static_cast<std::uint64_t>(without)));
        CHECK(mesh.isMovable == (mesh.objectId == static_cast<std::uint64_t>(movable)));
    }
    CHECK(fixed != stationary);

    REQUIRE(f.world.GetTransforms().SetMobility(fixed, Mobility::Movable) == TransformResult::Success);
    f.Extract();
    for (const auto& mesh : f.proxy.meshes)
    {
        CHECK((mesh.objectId != static_cast<std::uint64_t>(fixed) || mesh.isMovable));
    }
}

TEST_CASE("SceneExtractor: a hidden mesh, and no camera, keep the assets loaded")
{
    ScopedRetainedFrames retained(2);
    ExtractorFixture f;
    const Entity entity = f.AddMesh(f.mesh);
    f.Load();
    REQUIRE(f.proxy.meshes.size() == 1);

    f.world.GetRegistry().get<MeshComponent>(entity).m_isVisible = false;
    for (int frame = 0; frame < 5; ++frame)
    {
        f.Extract();
        CHECK(f.proxy.meshes.empty());
        CHECK(f.proxy.materials.empty());
        CHECK(f.proxy.assets.releasedMeshes.empty());
        CHECK(f.proxy.assets.releasedMaterials.empty());
    }
    f.world.GetRegistry().get<MeshComponent>(entity).m_isVisible = true;
    for (int frame = 0; frame < 5; ++frame)
    {
        f.Extract({0, 0});
        CHECK(f.proxy.assets.releasedMeshes.empty());
    }
    f.Extract();
    CHECK(f.proxy.meshes.size() == 1);

    f.world.Destroy(entity);
    f.Extract();
    f.Extract();
    f.Extract();
    CHECK(f.proxy.assets.releasedMeshes.size() == 1);
    CHECK(f.proxy.assets.releasedMaterials.size() == 2); // With the grid of its other slot.
    CHECK(f.proxy.assets.releasedTextures.size() == 1);
}

TEST_CASE("SceneExtractor: a mesh that fails is not drawn")
{
    ExtractorFixture f;
    const AssetId missing = AssetId::FromPath("Missing.rmesh");
    f.AddMesh(missing);
    for (int frame = 0; frame < 4; ++frame)
    {
        f.Extract();
        CHECK(f.proxy.meshes.empty());
        CHECK(f.proxy.assets.loadedMeshes.empty());
    }
    CHECK(f.log->m_entries.size() == 1);
}

TEST_CASE("SceneExtractor: directional lights")
{
    ExtractorFixture f;
    const Entity sun = f.AddEntity({5.0, 6.0, 7.0});
    f.world.GetRegistry().emplace<DirectionalLightComponent>(sun);
    f.Extract();
    REQUIRE(f.proxy.directionalLights.size() == 1);
    CHECK(f.proxy.directionalLights[0].direction == glm::vec3(0.0f, 0.0f, -1.0f));
    CHECK(f.proxy.directionalLights[0].color == glm::vec3(1.0f));
    CHECK(f.proxy.directionalLights[0].illuminance == 100000.0f);
    CHECK(f.proxy.directionalLights[0].angularRadius == doctest::Approx(glm::radians(0.545f)));

    WorldTransform down;
    down.m_rotation = glm::angleAxis(glm::radians(-90.0), glm::dvec3(1.0, 0.0, 0.0));
    down.m_scale = glm::dvec3(3.0);
    REQUIRE(f.world.GetTransforms().SetLocal(sun, down) == TransformResult::Success);
    auto& light = f.world.GetRegistry().get<DirectionalLightComponent>(sun);
    light.m_color = glm::vec3(0.5f, -1.0f, std::numeric_limits<float>::quiet_NaN());
    light.m_illuminance = -5.0f;
    light.m_angularRadius = 90.0f;
    f.Extract();
    REQUIRE(f.proxy.directionalLights.size() == 1);
    CHECK(f.proxy.directionalLights[0].direction.y == doctest::Approx(-1.0f));
    CHECK(glm::length(f.proxy.directionalLights[0].direction) == doctest::Approx(1.0f));
    CHECK(f.proxy.directionalLights[0].color == glm::vec3(0.5f, 0.0f, 0.0f));
    CHECK(f.proxy.directionalLights[0].illuminance == 0.0f);
    CHECK(f.proxy.directionalLights[0].angularRadius == doctest::Approx(glm::radians(20.0f)));
    CHECK(f.proxy.directionalLights[0].isCastingShadows);
    light.m_angularRadius = 0.0f;
    light.m_castShadows = false;
    f.Extract();
    CHECK_FALSE(f.proxy.directionalLights[0].isCastingShadows);
    CHECK(f.proxy.directionalLights[0].angularRadius == doctest::Approx(glm::radians(0.25f)));
}

TEST_CASE("SceneExtractor: point and spot lights, in candelas and radians")
{
    ExtractorFixture f;
    const Entity bulb = f.AddEntity({1'000'000.5, 2.0, -3.0});
    f.world.GetRegistry().emplace<PointLightComponent>(bulb);
    const Entity spot = f.world.Create();
    TransformDesc desc;
    desc.m_local.m_rotation = glm::angleAxis(glm::radians(-90.0), glm::dvec3(1.0, 0.0, 0.0));
    desc.m_local.m_scale = glm::dvec3(5.0);
    desc.m_mobility = Mobility::Static;
    REQUIRE(f.world.GetTransforms().Add(spot, desc) == TransformResult::Success);
    auto& cone = f.world.GetRegistry().emplace<SpotLightComponent>(spot);
    cone.m_unit = LightUnit::Candela;
    cone.m_intensity = 120.0f;
    cone.m_innerAngle = 60.0f; // Over the outer one.
    cone.m_outerAngle = 40.0f;
    cone.m_sourceRadius = 0.1f;
    cone.m_maxDistance = 50.0f;
    cone.m_maxShadowDistance = 30.0f;
    cone.m_castShadows = false;
    f.world.GetRegistry().emplace<PointLightComponent>(f.world.Create()); // Without transform.

    f.Extract({0, 0}); // Also without camera.
    REQUIRE(f.proxy.punctualLights.size() == 2);
    const auto& point = f.proxy.punctualLights[0];
    CHECK(point.type == reality::renderer::PunctualLightType::Point);
    CHECK(point.position == glm::dvec3(1'000'000.5, 2.0, -3.0));
    CHECK(point.intensity == doctest::Approx(800.0 / (4.0 * 3.14159265358979)));
    CHECK(point.color == glm::vec3(1.0f));
    CHECK(point.range == 10.0f);
    CHECK(point.sourceRadius == 0.03f);
    CHECK(point.maxDistance == 0.0f);
    CHECK(point.maxShadowDistance == 0.0f);
    CHECK(point.isCastingShadows);
    CHECK(point.isMovable);
    CHECK(point.objectId == static_cast<std::uint64_t>(bulb));

    const auto& second = f.proxy.punctualLights[1];
    CHECK(second.type == reality::renderer::PunctualLightType::Spot);
    CHECK(second.intensity == 120.0f);
    CHECK(second.direction.y == doctest::Approx(-1.0f));
    CHECK(glm::length(second.direction) == doctest::Approx(1.0f));
    CHECK(second.outerAngle == doctest::Approx(glm::radians(40.0f)));
    CHECK(second.innerAngle == second.outerAngle);
    CHECK(second.sourceRadius == 0.1f);
    CHECK(second.maxDistance == 50.0f);
    CHECK(second.maxShadowDistance == 30.0f);
    CHECK_FALSE(second.isCastingShadows);
    CHECK_FALSE(second.isMovable);
    // An entity may have both lights.
    CHECK(second.objectId == ~static_cast<std::uint64_t>(spot));

    // What is not valid gives nothing to draw, and no light stays behind.
    auto& light = f.world.GetRegistry().get<PointLightComponent>(bulb);
    light.m_color = glm::vec3(0.5f, -1.0f, std::numeric_limits<float>::quiet_NaN());
    light.m_intensity = -1.0f;
    light.m_range = std::numeric_limits<float>::infinity();
    light.m_sourceRadius = -0.5f;
    light.m_maxDistance = -1.0f;
    light.m_maxShadowDistance = -1.0f;
    f.world.Destroy(spot);
    f.Extract();
    REQUIRE(f.proxy.punctualLights.size() == 1);
    CHECK(f.proxy.punctualLights[0].color == glm::vec3(0.5f, 0.0f, 0.0f));
    CHECK(f.proxy.punctualLights[0].intensity == 0.0f);
    CHECK(f.proxy.punctualLights[0].range == 0.0f);
    CHECK(f.proxy.punctualLights[0].sourceRadius == 0.0f);
    CHECK(f.proxy.punctualLights[0].maxDistance == 0.0f);
    CHECK(f.proxy.punctualLights[0].maxShadowDistance == 0.0f);
}

TEST_CASE("SceneExtractor: without the component there is no environment")
{
    ExtractorFixture f;
    f.Extract();
    CHECK_FALSE(f.proxy.environment.has_value());

    const Entity sky = f.world.Create(); // It needs no transform.
    f.world.GetRegistry().emplace<EnvironmentComponent>(sky);
    f.Extract();
    REQUIRE(f.proxy.environment.has_value());
    CHECK(f.proxy.environment->texture.m_value == 0);
    CHECK(f.proxy.environment->color == glm::vec3(1.0f));
    CHECK(f.proxy.environment->intensity == 30000.0f);
    CHECK(f.proxy.environment->rotation == 0.0f);

    f.world.Destroy(sky);
    f.Extract();
    CHECK_FALSE(f.proxy.environment.has_value());
}

TEST_CASE("SceneExtractor: the values of the environment")
{
    ExtractorFixture f;
    auto& sky = f.world.GetRegistry().emplace<EnvironmentComponent>(f.world.Create());
    sky.m_skyColor = glm::vec3(0.5f, -1.0f, std::numeric_limits<float>::infinity());
    sky.m_skyIntensity = -5.0f;
    sky.m_skyRotation = -90.0f;
    f.Extract({0, 0}); // Also without camera.
    REQUIRE(f.proxy.environment.has_value());
    CHECK(f.proxy.environment->color == glm::vec3(0.5f, 0.0f, 0.0f));
    CHECK(f.proxy.environment->intensity == 0.0f);
    CHECK(f.proxy.environment->rotation == doctest::Approx(glm::radians(-90.0f)));

    sky.m_skyIntensity = std::numeric_limits<float>::quiet_NaN();
    sky.m_skyRotation = std::numeric_limits<float>::quiet_NaN();
    f.Extract();
    REQUIRE(f.proxy.environment.has_value());
    CHECK(f.proxy.environment->intensity == 0.0f);
    CHECK(f.proxy.environment->rotation == 0.0f);
}

TEST_CASE("SceneExtractor: no environment while the texture of the sky is loading")
{
    ExtractorFixture f;
    f.world.GetRegistry().emplace<EnvironmentComponent>(f.world.Create()).m_skyTexture = f.texture;
    f.source.CloseGate();
    for (int frame = 0; frame < 3; ++frame)
    {
        f.Extract();
        CHECK_FALSE(f.proxy.environment.has_value());
        CHECK(f.proxy.assets.loadedTextures.empty());
    }
    f.source.OpenGate();
    f.Wait<TextureView>(f.texture);

    // Announced in the same frame that first uses it.
    f.Extract();
    REQUIRE(f.proxy.assets.loadedTextures.size() == 1);
    CHECK(f.proxy.assets.loadedTextures[0].GetId() == f.texture);
    REQUIRE(f.proxy.environment.has_value());
    CHECK(f.proxy.environment->texture == f.texture);
}

TEST_CASE("SceneExtractor: no environment if the texture of the sky fails")
{
    ExtractorFixture f;
    f.world.GetRegistry().emplace<EnvironmentComponent>(f.world.Create()).m_skyTexture =
        AssetId::FromPath("Missing.dds");
    for (int frame = 0; frame < 4; ++frame)
    {
        f.Extract();
        CHECK_FALSE(f.proxy.environment.has_value());
        CHECK(f.proxy.assets.loadedTextures.empty());
    }
    CHECK(f.log->m_entries.size() == 1);
}

TEST_CASE("SceneExtractor: asserts on transforms that are not up to date")
{
    ExtractorFixture f;
    ScopedAssertRecorder asserts;
    f.extractor.Extract(f.world, f.camera, {16, 9}, f.proxy);
    CHECK(asserts.GetCount() == 1);
}

TEST_CASE("SceneExtractor: the quads of the UI wait for their textures, in order")
{
    ExtractorFixture f;
    const AssetId missing = AssetId::FromPath("Missing.dds");
    reality::renderer::UiProxy ui;
    int count = 0;
    for (const AssetId id : {AssetId{}, f.texture, f.texture, missing, AssetId{}, f.texture})
    {
        ui.quads.push_back({.texture = id, .rotation = static_cast<float>(count++)});
    }
    const auto extract = [&] {
        f.Extract({0, 0}); // It needs no camera.
        CHECK(f.proxy.ui.quads.empty());
        f.extractor.ExtractUi(ui, f.proxy);
        std::vector<int> order;
        for (const reality::renderer::UiQuad& quad : f.proxy.ui.quads)
        {
            order.push_back(static_cast<int>(quad.rotation));
        }
        return order;
    };
    f.source.CloseGate();
    CHECK(extract() == std::vector<int>{0, 4});
    CHECK(extract() == std::vector<int>{0, 4});
    f.source.OpenGate();
    f.Wait<TextureView>(f.texture);
    CHECK(extract() == std::vector<int>{0, 1, 2, 4, 5});
    REQUIRE(f.proxy.assets.loadedTextures.size() == 1); // Announced in the frame that first draws it.
    CHECK(f.proxy.assets.loadedTextures[0].GetId() == f.texture);

    // Several times in a frame: one after another.
    f.extractor.ExtractUi(ui, f.proxy);
    CHECK(f.proxy.ui.quads.size() == 10);
}

TEST_CASE("SceneExtractor: a texture is released when the UI stops drawing it")
{
    ScopedRetainedFrames retained(2);
    ExtractorFixture f;
    reality::renderer::UiProxy ui;
    ui.quads.push_back({.texture = f.texture});
    f.Extract();
    f.extractor.ExtractUi(ui, f.proxy);
    f.Wait<TextureView>(f.texture);
    for (int frame = 0; frame < 5; ++frame)
    {
        f.Extract();
        f.extractor.ExtractUi(ui, f.proxy);
        CHECK(f.proxy.ui.quads.size() == 1);
        CHECK(f.proxy.assets.releasedTextures.empty());
    }
    f.Extract();
    f.Extract();
    f.Extract();
    CHECK(f.proxy.assets.releasedTextures.size() == 1);
}

TEST_CASE("SceneExtractor: a steady UI allocates nothing")
{
    ExtractorFixture f;
    reality::renderer::UiProxy ui;
    for (int i = 0; i < 1000; ++i)
    {
        ui.quads.push_back({.texture = i % 2 == 0 ? f.texture : AssetId{}});
    }
    f.Extract();
    f.extractor.ExtractUi(ui, f.proxy);
    f.Wait<TextureView>(f.texture);
    for (int frame = 0; frame < 3; ++frame)
    {
        f.Extract();
        f.extractor.ExtractUi(ui, f.proxy);
    }
    REQUIRE(f.proxy.ui.quads.size() == 1000);
    const std::size_t before = AllocationCounter::GetCount();
    for (int frame = 0; frame < 20; ++frame)
    {
        f.extractor.Extract(f.world, f.camera, {1600, 900}, f.proxy);
        f.extractor.ExtractUi(ui, f.proxy);
    }
    CHECK(AllocationCounter::GetCount() == before);
}

TEST_CASE("SceneExtractor: a steady scene allocates nothing")
{
    ExtractorFixture f;
    for (int i = 0; i < 100; ++i)
    {
        f.AddMesh(f.mesh);
        f.world.GetRegistry().emplace<PointLightComponent>(f.AddEntity());
        f.world.GetRegistry().emplace<SpotLightComponent>(f.AddEntity());
    }
    f.world.GetRegistry().emplace<DirectionalLightComponent>(f.AddEntity());
    f.world.GetRegistry().emplace<EnvironmentComponent>(f.world.Create()).m_skyTexture = f.texture;
    f.Load();
    f.Extract();
    REQUIRE(f.proxy.meshes.size() == 100);
    REQUIRE(f.proxy.environment.has_value());
    const std::size_t before = AllocationCounter::GetCount();
    for (int frame = 0; frame < 100; ++frame)
    {
        f.extractor.Extract(f.world, f.camera, {1600, 900}, f.proxy);
    }
    CHECK(AllocationCounter::GetCount() == before);
}

TEST_CASE("SceneExtractor: the selection marks its mesh, not those of its children")
{
    ExtractorFixture f;
    const Entity parent = f.AddMesh(f.mesh);
    const Entity child = f.AddMesh(f.mesh);
    REQUIRE(f.world.GetTransforms().SetParent(child, parent) == TransformResult::Success);
    f.Load();
    const auto isSelected = [&f](Entity entity) {
        for (const reality::renderer::MeshProxy& mesh : f.proxy.meshes)
        {
            if (mesh.objectId == static_cast<std::uint64_t>(entity))
            {
                return mesh.isSelected;
            }
        }
        FAIL("The mesh is not in the proxy");
        return false;
    };
    CHECK_FALSE(isSelected(parent));
    CHECK_FALSE(isSelected(child));

    f.world.GetRegistry().emplace<SelectedComponent>(parent);
    f.Extract();
    CHECK(isSelected(parent));
    CHECK_FALSE(isSelected(child));

    f.world.GetRegistry().remove<SelectedComponent>(parent);
    f.Extract();
    CHECK_FALSE(isSelected(parent));
}

TEST_CASE("SceneExtractor: the assets of the kept world do not expire while another one is drawn")
{
    ScopedRetainedFrames retained(2);
    ExtractorFixture f;
    f.AddMesh(f.mesh);
    f.Load();
    const std::size_t reads = f.source.GetReadCount();

    const World preview;
    f.extractor.KeepLoaded(&f.world);
    for (int frame = 0; frame < 8; ++frame)
    {
        f.extractor.Extract(preview, kNullEntity, {1600, 900}, f.proxy);
        CHECK(f.proxy.meshes.empty());
        CHECK(f.proxy.assets.releasedMeshes.empty());
        CHECK(f.proxy.assets.releasedMaterials.empty());
        CHECK(f.proxy.assets.releasedTextures.empty());
    }
    f.extractor.KeepLoaded(nullptr);
    f.Extract();
    CHECK(f.proxy.meshes.size() == 1);
    CHECK(f.proxy.assets.loadedMeshes.empty());
    CHECK(f.source.GetReadCount() == reads);
}
