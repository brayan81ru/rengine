#include "SandboxFlashlight.h"

#include <RealityCore/CVar/CVar.h>
#include <RealityEngine/Light/LightPresets.h>
#include <RealityEngine/Scene/World.h>
#include <RealityEngine/Transform/TagComponent.h>

#include <vector>

namespace reality::sandbox
{

namespace
{

core::CVar<bool> CVarFlashlight("sys.Sandbox.Flashlight", false, "Whether the camera carries a flashlight.");

constexpr engine::Tag kTag = engine::Tag::FromName("SandboxFlashlight");
constexpr glm::dvec3 kHand(0.25, -0.2, -0.1); // From the camera, meters.

} // namespace

void SandboxFlashlight::Toggle()
{
    CVarFlashlight.Set(!CVarFlashlight.Get());
}

void SandboxFlashlight::Update(engine::World& world, engine::Entity camera)
{
    const bool isOn = CVarFlashlight.Get();
    if (isOn == world.IsAlive(m_entity))
    {
        return;
    }
    if (!isOn)
    {
        world.Destroy(m_entity);
        m_entity = engine::kNullEntity;
        return;
    }
    m_entity = world.Create();
    core::WorldTransform local;
    local.m_position = kHand;
    // Cannot fail: a new entity, and the camera has a transform and is Movable.
    static_cast<void>(world.GetTransforms().Add(m_entity, {.m_local = local, .m_parent = camera}));
    world.GetRegistry().emplace<engine::SpotLightComponent>(
        m_entity, engine::LightPresets::Make(engine::SpotLightPreset::Flashlight));
    world.GetRegistry().emplace<engine::TagComponent>(m_entity).Add(kTag);
}

void SandboxFlashlight::Reset(engine::World& world)
{
    std::vector<engine::Entity> loaded;
    for (const auto [entity, tags] : world.GetRegistry().view<engine::TagComponent>().each())
    {
        if (tags.Has(kTag))
        {
            loaded.push_back(entity);
        }
    }
    for (const engine::Entity entity : loaded)
    {
        world.Destroy(entity);
    }
    m_entity = engine::kNullEntity;
}

} // namespace reality::sandbox
