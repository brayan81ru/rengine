#include <RealityEditor/Viewport/SceneIconTool.h>

#include <RealityCore/CVar/CVar.h>
#include <RealityEditor/Commands/SceneEditState.h>
#include <RealityEditor/Scene/EntityAppearance.h>
#include <RealityEditor/Scene/IEditedScene.h>
#include <RealityEditor/Viewport/ViewportToolFrame.h>
#include <RealityEditorUI/Icons/IconDrawing.h>
#include <RealityEditorUI/Theme/EditorTheme.h>
#include <RealityEngine/Camera/CameraComponent.h>
#include <RealityEngine/Light/DirectionalLightComponent.h>
#include <RealityEngine/Light/PointLightComponent.h>
#include <RealityEngine/Light/SpotLightComponent.h>
#include <RealityEngine/Scene/World.h>
#include <RealityEngine/Serialization/SceneContext.h>
#include <RealityEngine/Serialization/SceneEntityIds.h>
#include <RealityEngine/Transform/TransformComponent.h>

#include <algorithm>
#include <cmath>

namespace reality::editor
{
namespace
{

core::CVar<bool> CVarShowIcons("sys.Editor.Viewport.ShowIcons", true, "Icons of the lights and cameras over the scene.");

constexpr float kIconSize = 16.0f; // Without scale, of the previous editor.
constexpr float kPickRadius = 0.75f; // Of the size of the icon.

} // namespace

bool SceneIconTool::Update(const ViewportToolFrame& frame)
{
    m_icons.clear();
    if (!CVarShowIcons.Get())
    {
        return false;
    }
    const editorui::EditorTheme& theme = editorui::EditorTheme::Get();
    const editorui::EditorPalette& palette = theme.GetPalette();
    const float size = kIconSize * theme.GetScale();

    const engine::SceneContext context = m_state.GetScene().GetContext();
    engine::Registry& registry = context.world.GetRegistry();
    const ImVec2 min = frame.projection.GetScreenPosition();
    const ImVec2 area = frame.projection.GetScreenSize();
    for (const engine::Entity entity : registry.view<engine::TransformComponent>())
    {
        if (!registry.any_of<engine::CameraComponent, engine::DirectionalLightComponent, engine::PointLightComponent,
                             engine::SpotLightComponent>(entity))
        {
            continue;
        }
        const std::optional<ImVec2> center =
            frame.projection.ToScreen(context.world.GetTransforms().GetWorld(entity).m_position);
        if (center && center->x >= min.x && center->x <= min.x + area.x && center->y >= min.y
            && center->y <= min.y + area.y)
        {
            m_icons.push_back({context.ids.GetOrCreate(entity), *center});
        }
    }

    const ImVec2 mouse = ImGui::GetIO().MousePos;
    const ScreenIcon* hovered = nullptr;
    float nearest = std::max(size * kPickRadius, 10.0f);
    for (const ScreenIcon& icon : m_icons)
    {
        const float distance = std::hypot(icon.center.x - mouse.x, icon.center.y - mouse.y);
        if (frame.canStart && distance <= nearest)
        {
            nearest = distance;
            hovered = &icon;
        }
    }

    Selection& selection = m_state.GetSelection();
    for (const ScreenIcon& icon : m_icons)
    {
        const bool isSelected = selection.Contains(icon.entity);
        const bool isHovered = &icon == hovered;
        if (isSelected || isHovered)
        {
            ImVec4 wash = isSelected ? palette.accent : palette.headerHovered;
            wash.w *= isSelected ? 0.22f : 0.55f;
            frame.drawList.AddCircleFilled(icon.center, size * (isSelected ? 0.88f : 0.72f),
                                           ImGui::GetColorU32(wash), 24);
        }
        ImVec4 shadow = palette.overlayShadow;
        shadow.w *= 0.55f;
        frame.drawList.AddCircleFilled(icon.center, size * 0.62f, ImGui::GetColorU32(shadow), 20);
        if (isSelected || isHovered)
        {
            ImVec4 ring = isSelected ? palette.accentHovered : palette.accent;
            ring.w *= isSelected ? 0.95f : 0.72f;
            frame.drawList.AddCircle(icon.center, size * 0.72f, ImGui::GetColorU32(ring), 24,
                                     std::max(1.0f, size * (isSelected ? 0.11f : 0.07f)));
        }
        const engine::Entity entity = context.ids.Find(icon.entity);
        editorui::DrawIcon(frame.drawList, EntityAppearance::GetIcon(context.world, entity),
                           ImVec2(icon.center.x - size * 0.5f, icon.center.y - size * 0.5f), size,
                           ImGui::GetColorU32(EntityAppearance::GetIconColor(context.world, entity, palette)));
    }

    if (hovered == nullptr)
    {
        return false;
    }
    ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
    if (ImGui::IsMouseClicked(ImGuiMouseButton_Left))
    {
        if (ImGui::GetIO().KeyCtrl || ImGui::GetIO().KeyShift)
        {
            selection.Toggle(hovered->entity);
        }
        else
        {
            selection.Select(hovered->entity);
        }
    }
    return true;
}

} // namespace reality::editor
