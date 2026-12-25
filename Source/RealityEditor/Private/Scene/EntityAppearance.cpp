#include <RealityEditor/Scene/EntityAppearance.h>

#include <RealityEditorUI/Theme/EditorPalette.h>
#include <RealityEngine/Camera/CameraComponent.h>
#include <RealityEngine/Environment/EnvironmentComponent.h>
#include <RealityEngine/Light/DirectionalLightComponent.h>
#include <RealityEngine/Light/PointLightComponent.h>
#include <RealityEngine/Light/SpotLightComponent.h>
#include <RealityEngine/RenderBridge/MeshComponent.h>
#include <RealityEngine/Scene/NameComponent.h>
#include <RealityEngine/Scene/World.h>

#include <imgui.h>

namespace reality::editor
{
namespace
{

enum class Kind
{
    Camera,
    DirectionalLight,
    PointLight,
    SpotLight,
    Environment,
    Mesh,
    Entity,
};

Kind GetKind(const engine::World& world, engine::Entity entity)
{
    const engine::Registry& registry = world.GetRegistry();
    if (registry.all_of<engine::CameraComponent>(entity))
    {
        return Kind::Camera;
    }
    if (registry.all_of<engine::DirectionalLightComponent>(entity))
    {
        return Kind::DirectionalLight;
    }
    if (registry.all_of<engine::PointLightComponent>(entity))
    {
        return Kind::PointLight;
    }
    if (registry.all_of<engine::SpotLightComponent>(entity))
    {
        return Kind::SpotLight;
    }
    if (registry.all_of<engine::EnvironmentComponent>(entity))
    {
        return Kind::Environment;
    }
    return registry.all_of<engine::MeshComponent>(entity) ? Kind::Mesh : Kind::Entity;
}

// Pulled toward the gray of the icons, so that a long hierarchy stays calm, as the previous editor did.
ImVec4 Soften(const ImVec4& color, const ImVec4& tint) noexcept
{
    constexpr float kAmount = 0.35f;
    return ImVec4(color.x + (tint.x - color.x) * kAmount, color.y + (tint.y - color.y) * kAmount,
                  color.z + (tint.z - color.z) * kAmount, color.w);
}

} // namespace

std::string EntityAppearance::GetName(const engine::World& world, engine::Entity entity)
{
    const engine::NameComponent* const name = world.GetRegistry().try_get<engine::NameComponent>(entity);
    return name != nullptr && !name->m_name.empty() ? name->m_name : std::string(GetType(world, entity));
}

const char* EntityAppearance::GetType(const engine::World& world, engine::Entity entity)
{
    switch (GetKind(world, entity))
    {
    case Kind::Camera: return "Camera";
    case Kind::DirectionalLight: return "Directional Light";
    case Kind::PointLight: return "Point Light";
    case Kind::SpotLight: return "Spot Light";
    case Kind::Environment: return "Environment";
    case Kind::Mesh: return "Mesh";
    case Kind::Entity: break;
    }
    return "Entity";
}

editorui::Icon EntityAppearance::GetIcon(const engine::World& world, engine::Entity entity)
{
    switch (GetKind(world, entity))
    {
    case Kind::Camera: return editorui::Icon::Camera;
    case Kind::DirectionalLight:
    case Kind::PointLight:
    case Kind::SpotLight: return editorui::Icon::Light;
    case Kind::Environment: return editorui::Icon::Environment;
    case Kind::Mesh: return editorui::Icon::Mesh;
    case Kind::Entity: break;
    }
    return editorui::Icon::Cube;
}

ImVec4 EntityAppearance::GetIconColor(const engine::World& world, engine::Entity entity,
                                      const editorui::EditorPalette& palette)
{
    switch (GetKind(world, entity))
    {
    case Kind::Camera: return Soften(palette.accent, palette.iconTint);
    case Kind::DirectionalLight:
    case Kind::PointLight:
    case Kind::SpotLight: return Soften(palette.warning, palette.iconTint);
    case Kind::Environment: return Soften(palette.success, palette.iconTint);
    case Kind::Mesh:
    case Kind::Entity: break;
    }
    return palette.textMuted;
}

} // namespace reality::editor
