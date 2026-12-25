#include <RealityEditor/Scene/EntityTemplates.h>

#include <RealityCore/CVar/CVar.h>
#include <RealityCore/Formats/AssetId.h>
#include <RealityEditor/Properties/EulerAngles.h>
#include <RealityEngine/Camera/CameraComponent.h>
#include <RealityEngine/Light/DirectionalLightComponent.h>
#include <RealityEngine/Light/PointLightComponent.h>
#include <RealityEngine/Light/SpotLightComponent.h>
#include <RealityEngine/RenderBridge/MeshComponent.h>
#include <RealityEngine/Scene/NameComponent.h>
#include <RealityEngine/Scene/World.h>

#include <array>
#include <string>

namespace reality::editor
{
namespace
{

core::CVar<std::string> CVarPrimitives("sys.Editor.Primitives", "Editor/Primitives",
                                       "Folder of the meshes of the menu Create, as a logical path.");

struct Template
{
    const char* name;
    const char* command;
    const char* mesh; // nullptr: none.
};

constexpr std::array<Template, static_cast<std::size_t>(EntityTemplate::Count)> kTemplates{{
    {"Empty", "create.empty", nullptr},
    {"Cube", "create.cube", "Cube"},
    {"Sphere", "create.sphere", "Sphere"},
    {"Plane", "create.plane", "Plane"},
    {"Capsule", "create.capsule", "Capsule"},
    {"Camera", "create.camera", nullptr},
    {"Directional Light", "create.directionalLight", nullptr},
    {"Point Light", "create.pointLight", nullptr},
    {"Spot Light", "create.spotLight", nullptr},
}};

const Template& Get(EntityTemplate kind) noexcept
{
    return kTemplates[static_cast<std::size_t>(kind)];
}

// Those of the previous editor. The illuminance is the one of a clear day; the punctual lights keep the lumens that
// their components have.
constexpr float kSunIlluminance = 100000.0f;
constexpr float kPointRange = 12.0f;
constexpr float kSpotRange = 14.0f;
constexpr float kSpotInnerAngle = 18.0f;
constexpr float kSpotOuterAngle = 32.0f;

} // namespace

const char* EntityTemplates::GetName(EntityTemplate kind) noexcept
{
    return Get(kind).name;
}

const char* EntityTemplates::GetCommand(EntityTemplate kind) noexcept
{
    return Get(kind).command;
}

engine::Entity EntityTemplates::Create(engine::World& world, EntityTemplate kind)
{
    const engine::Entity entity = world.Create();
    engine::Registry& registry = world.GetRegistry();
    registry.emplace<engine::NameComponent>(entity, Get(kind).name);

    core::WorldTransform local;
    const auto place = [&local](const glm::dvec3& position, const glm::dvec3& degrees) {
        local.m_position = position;
        local.m_rotation = EulerAngles::ToRotation(degrees);
    };
    switch (kind)
    {
    case EntityTemplate::Camera: registry.emplace<engine::CameraComponent>(entity); break;
    case EntityTemplate::DirectionalLight:
        registry.emplace<engine::DirectionalLightComponent>(entity).m_illuminance = kSunIlluminance;
        place({}, {-45.0, -30.0, 0.0});
        break;
    case EntityTemplate::PointLight:
        registry.emplace<engine::PointLightComponent>(entity).m_range = kPointRange;
        place({0.0, 3.0, 0.0}, {});
        break;
    case EntityTemplate::SpotLight:
    {
        auto& light = registry.emplace<engine::SpotLightComponent>(entity);
        light.m_range = kSpotRange;
        light.m_innerAngle = kSpotInnerAngle;
        light.m_outerAngle = kSpotOuterAngle;
        place({0.0, 4.0, 0.0}, {-90.0, 0.0, 0.0});
        break;
    }
    default: break;
    }
    if (const char* const mesh = Get(kind).mesh)
    {
        registry.emplace<engine::MeshComponent>(entity).m_mesh =
            core::AssetId::FromPath(CVarPrimitives.Get() + "/" + mesh + ".rmesh");
    }
    // Cannot fail: a new entity without parent.
    static_cast<void>(world.GetTransforms().Add(entity, {.m_local = local}));
    return entity;
}

} // namespace reality::editor
