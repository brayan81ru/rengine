#include <RealityEngine/RenderBridge/SceneExtractor.h>

#include <RealityCore/Assert/Assert.h>
#include <RealityCore/Formats/EngineContent.h>
#include <RealityEngine/Camera/CameraComponent.h>
#include <RealityEngine/Camera/CameraOptics.h>
#include <RealityEngine/Environment/EnvironmentComponent.h>
#include <RealityEngine/Light/DirectionalLightComponent.h>
#include <RealityEngine/Light/PointLightComponent.h>
#include <RealityEngine/Light/PunctualPhotometry.h>
#include <RealityEngine/Light/SpotLightComponent.h>
#include <RealityEngine/RenderBridge/MeshComponent.h>
#include <RealityEngine/RenderBridge/SelectedComponent.h>
#include <RealityEngine/Scene/World.h>
#include <RealityEngine/Transform/TransformComponent.h>
#include <RealityEngine/Transform/WorldTransformComponent.h>
#include <RealityRenderer/Scene/SceneProxy.h>

#include <glm/gtc/quaternion.hpp>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>

namespace reality::engine
{
namespace
{

// For what the component says it is not negative. What is not finite counts as 0.
float NotNegative(float value) noexcept
{
    return std::isfinite(value) && value > 0.0f ? value : 0.0f;
}

glm::vec3 NotNegative(const glm::vec3& value) noexcept
{
    return glm::vec3(NotNegative(value.r), NotNegative(value.g), NotNegative(value.b));
}

void ExtractCamera(const World& world, Entity entity, rhi::Extent2D extent, renderer::SceneProxy& proxy)
{
    const Registry& registry = world.GetRegistry();
    if (extent.IsEmpty() || !world.IsAlive(entity)
        || !registry.all_of<CameraComponent, WorldTransformComponent>(entity))
    {
        return;
    }
    const CameraComponent& camera = registry.get<CameraComponent>(entity);
    const core::WorldTransform& transform = registry.get<WorldTransformComponent>(entity).Get();

    renderer::CameraProxy& result = proxy.camera.emplace();
    result.position = transform.m_position;
    result.rotation = transform.m_rotation;
    result.projection = CameraOptics::MakeProjection(
        camera, static_cast<float>(extent.width) / static_cast<float>(extent.height));
    result.nearPlane = CameraOptics::GetNearPlane(camera);
    result.ev100 = CameraOptics::GetEv100(camera);
    result.extent = extent;
}

// What a slot shows: its material in the component, the one of the mesh or, without any, the grid of the engine.
core::AssetId GetMaterial(const MeshComponent& mesh, const RenderMeshInfo& info, std::size_t slot) noexcept
{
    if (slot < mesh.m_materials.size() && mesh.m_materials[slot].m_value != 0)
    {
        return mesh.m_materials[slot];
    }
    return info.materials[slot].m_value != 0 ? info.materials[slot] : core::EngineContent::kDefaultMaterial;
}

void ExtractMeshes(const World& world, RenderAssets& assets, renderer::SceneProxy& proxy)
{
    for (const auto [entity, mesh, transform, local] :
         world.GetRegistry()
             .view<const MeshComponent, const WorldTransformComponent, const TransformComponent>()
             .each())
    {
        if (mesh.m_mesh.m_value == 0)
        {
            continue;
        }
        const RenderMeshInfo* const info = assets.UseMesh(mesh.m_mesh);
        if (info == nullptr)
        {
            continue;
        }

        // Also when hidden, to keep them loaded.
        const std::size_t firstMaterial = proxy.materials.size();
        for (std::size_t slot = 0; slot < info->materials.size(); ++slot)
        {
            proxy.materials.push_back(assets.UseMaterial(GetMaterial(mesh, *info, slot)));
        }
        if (!mesh.m_isVisible)
        {
            proxy.materials.resize(firstMaterial);
            continue;
        }

        renderer::MeshProxy& result = proxy.meshes.emplace_back();
        result.world = transform.Get();
        result.localBounds = info->bounds;
        result.mesh = mesh.m_mesh;
        result.firstMaterial = static_cast<std::uint32_t>(firstMaterial);
        result.materialCount = static_cast<std::uint32_t>(info->materials.size());
        result.objectId = static_cast<std::uint64_t>(entity);
        const SelectedComponent* const selected = world.GetRegistry().try_get<SelectedComponent>(entity);
        result.isSelected = selected != nullptr;
        result.outlineColor = selected != nullptr ? selected->m_color : 0;
        result.isCastingShadows = mesh.m_castShadows;
        result.isMovable = local.GetMobility() == Mobility::Movable;
    }
}

void ExtractDirectionalLights(const World& world, renderer::SceneProxy& proxy)
{
    for (const auto [entity, light, transform] :
         world.GetRegistry().view<const DirectionalLightComponent, const WorldTransformComponent>().each())
    {
        const float angularRadius = std::isfinite(light.m_angularRadius)
            ? std::clamp(light.m_angularRadius, DirectionalLightComponent::kMinAngularRadius,
                         DirectionalLightComponent::kMaxAngularRadius)
            : DirectionalLightComponent::kMinAngularRadius;

        renderer::DirectionalLightProxy& result = proxy.directionalLights.emplace_back();
        result.direction =
            glm::vec3(glm::normalize(transform.Get().m_rotation * glm::dvec3(0.0, 0.0, -1.0)));
        result.color = NotNegative(light.m_color);
        result.illuminance = NotNegative(light.m_illuminance);
        result.angularRadius = glm::radians(angularRadius);
        result.isCastingShadows = light.m_castShadows;
    }
}

// What point and spot lights share.
template <typename Light>
renderer::PunctualLightProxy& AddPunctualLight(const Light& light, Entity entity, const core::WorldTransform& transform,
                                               const TransformComponent& local, renderer::SceneProxy& proxy)
{
    renderer::PunctualLightProxy& result = proxy.punctualLights.emplace_back();
    result.position = transform.m_position;
    result.color = NotNegative(light.m_color);
    result.intensity = PunctualPhotometry::GetCandelas(light);
    result.range = NotNegative(light.m_range);
    result.sourceRadius = NotNegative(light.m_sourceRadius);
    result.maxDistance = NotNegative(light.m_maxDistance);
    result.maxShadowDistance = NotNegative(light.m_maxShadowDistance);
    result.isCastingShadows = light.m_castShadows;
    result.isMovable = local.GetMobility() == Mobility::Movable;
    result.objectId = static_cast<std::uint64_t>(entity);
    return result;
}

void ExtractPunctualLights(const World& world, renderer::SceneProxy& proxy)
{
    for (const auto [entity, light, transform, local] :
         world.GetRegistry()
             .view<const PointLightComponent, const WorldTransformComponent, const TransformComponent>()
             .each())
    {
        AddPunctualLight(light, entity, transform.Get(), local, proxy).type = renderer::PunctualLightType::Point;
    }
    for (const auto [entity, light, transform, local] :
         world.GetRegistry()
             .view<const SpotLightComponent, const WorldTransformComponent, const TransformComponent>()
             .each())
    {
        renderer::PunctualLightProxy& result = AddPunctualLight(light, entity, transform.Get(), local, proxy);
        result.type = renderer::PunctualLightType::Spot;
        // An entity may have a point light and a spot, each one with its shadow: they need two ids. No world has so many
        // entities that one of them is the complement of another.
        result.objectId = ~result.objectId;
        result.direction =
            glm::vec3(glm::normalize(transform.Get().m_rotation * glm::dvec3(0.0, 0.0, -1.0)));
        result.innerAngle = glm::radians(PunctualPhotometry::GetInnerAngle(light));
        result.outerAngle = glm::radians(PunctualPhotometry::GetOuterAngle(light));
    }
}

void ExtractEnvironment(const World& world, RenderAssets& assets, renderer::SceneProxy& proxy)
{
    const auto view = world.GetRegistry().view<const EnvironmentComponent>();
    if (view.begin() == view.end())
    {
        return;
    }
    const EnvironmentComponent& environment = view.get<const EnvironmentComponent>(*view.begin());
    const core::AssetId texture = assets.UseTexture(environment.m_skyTexture);
    if (texture != environment.m_skyTexture)
    {
        return; // Loading or failed.
    }

    renderer::EnvironmentProxy& result = proxy.environment.emplace();
    result.texture = texture;
    result.color = NotNegative(environment.m_skyColor);
    result.intensity = NotNegative(environment.m_skyIntensity);
    // A negative angle is a turn the other way.
    result.rotation = std::isfinite(environment.m_skyRotation) ? glm::radians(environment.m_skyRotation) : 0.0f;
}

// Everything but the camera and the assets.
void ExtractContents(const World& world, RenderAssets& assets, renderer::SceneProxy& proxy)
{
    ExtractMeshes(world, assets, proxy);
    ExtractDirectionalLights(world, proxy);
    ExtractPunctualLights(world, proxy);
    ExtractEnvironment(world, assets, proxy);
}

// Uses what ExtractMeshes and ExtractEnvironment would, without drawing it.
void UseAssets(const World& world, RenderAssets& assets)
{
    for (const auto [entity, mesh] : world.GetRegistry().view<const MeshComponent>().each())
    {
        if (mesh.m_mesh.m_value == 0)
        {
            continue;
        }
        const RenderMeshInfo* const info = assets.UseMesh(mesh.m_mesh);
        if (info == nullptr)
        {
            continue;
        }
        for (std::size_t slot = 0; slot < info->materials.size(); ++slot)
        {
            assets.UseMaterial(GetMaterial(mesh, *info, slot));
        }
    }
    const auto environments = world.GetRegistry().view<const EnvironmentComponent>();
    if (environments.begin() != environments.end())
    {
        assets.UseTexture(environments.get<const EnvironmentComponent>(*environments.begin()).m_skyTexture);
    }
}

} // namespace

void SceneExtractor::Extract(const World& world, Entity camera, rhi::Extent2D extent, renderer::SceneProxy& proxy)
{
    REALITY_ASSERT(!world.GetTransforms().HasPendingChanges());
    proxy.Clear();
    m_assets.Update(proxy.assets);
    ExtractCamera(world, camera, extent, proxy);
    // Also without a camera: what is in the scene stays loaded while the window is minimized.
    ExtractContents(world, m_assets, proxy);
    if (m_keptWorld != nullptr && m_keptWorld != &world)
    {
        UseAssets(*m_keptWorld, m_assets);
    }
}

LoadProgress SceneExtractor::ExtractView(const World& world, renderer::SceneProxy& proxy)
{
    REALITY_ASSERT(!world.GetTransforms().HasPendingChanges());
    proxy.Clear();
    m_assets.BeginView();
    ExtractContents(world, m_assets, proxy);
    return m_assets.EndView();
}

void SceneExtractor::ExtractUi(const renderer::UiProxy& ui, renderer::SceneProxy& proxy)
{
    // A text is a run of quads with the same texture: it is asked for once.
    core::AssetId last{};
    bool isUsable = true; // Without a texture there is nothing to wait for.
    for (const renderer::UiQuad& quad : ui.quads)
    {
        if (quad.texture != last)
        {
            last = quad.texture;
            isUsable = m_assets.UseTexture(last) == last;
        }
        if (isUsable)
        {
            proxy.ui.quads.push_back(quad);
        }
    }
}

} // namespace reality::engine
