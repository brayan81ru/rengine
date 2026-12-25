#include <RealityEditor/Panels/SceneListPanel.h>

#include <RealityEditor/Scene/SceneSession.h>
#include <RealityEditorUI/Icons/IconDrawing.h>
#include <RealityEditorUI/Theme/EditorTheme.h>
#include <RealityEditorUI/Widgets/HelpText.h>
#include <RealityEditorUI/Widgets/IconButton.h>
#include <RealityEditorUI/Widgets/SearchField.h>
#include <RealityEngine/Camera/CameraComponent.h>
#include <RealityEngine/Environment/EnvironmentComponent.h>
#include <RealityEngine/Light/DirectionalLightComponent.h>
#include <RealityEngine/Light/PointLightComponent.h>
#include <RealityEngine/Light/SpotLightComponent.h>
#include <RealityEngine/RenderBridge/MeshComponent.h>
#include <RealityEngine/Scene/NameComponent.h>
#include <RealityEngine/Scene/World.h>

#include <imgui.h>

#include <cstdio>

namespace reality::editor
{
namespace
{

struct Kind
{
    const char* name;
    const char* type;
    editorui::Icon icon;
};

Kind GetKind(const engine::Registry& registry, engine::Entity entity)
{
    if (registry.all_of<engine::CameraComponent>(entity))
    {
        return {"Camera", "Camera", editorui::Icon::Camera};
    }
    if (registry.all_of<engine::DirectionalLightComponent>(entity))
    {
        return {"Directional Light", "Light", editorui::Icon::Light};
    }
    if (registry.any_of<engine::PointLightComponent, engine::SpotLightComponent>(entity))
    {
        return {"Light", "Light", editorui::Icon::Light};
    }
    if (registry.all_of<engine::EnvironmentComponent>(entity))
    {
        return {"Environment", "Sky", editorui::Icon::Environment};
    }
    if (registry.all_of<engine::MeshComponent>(entity))
    {
        return {"Mesh", "Mesh", editorui::Icon::Cube};
    }
    return {"Entity", "Entity", editorui::Icon::Scene};
}

} // namespace

void SceneListPanel::Draw()
{
    if (m_session == nullptr)
    {
        editorui::MutedText("No scene");
        return;
    }
    ImGui::SetNextItemWidth(-FLT_MIN);
    editorui::SearchField("##Search", m_search, "Search entities...");
    ImGui::BeginDisabled(); // Editing is of Ticket E.12.
    editorui::IconButton("##Create", editorui::Icon::Plus, "Create entity");
    ImGui::SameLine();
    editorui::IconButton("##Delete", editorui::Icon::Trash, "Delete selected entity");
    ImGui::SameLine();
    editorui::IconButton("##Duplicate", editorui::Icon::Duplicate, "Duplicate selected entity");
    ImGui::EndDisabled();

    const engine::Registry& registry = m_session->GetWorld().GetRegistry();
    const auto& entities = *registry.storage<engine::Entity>();
    if (ImGui::BeginTable("##Entities", 2,
                          ImGuiTableFlags_RowBg | ImGuiTableFlags_ScrollY | ImGuiTableFlags_BordersOuter
                              | ImGuiTableFlags_BordersInnerV,
                          ImVec2(0.0f, -ImGui::GetFrameHeightWithSpacing())))
    {
        ImGui::TableSetupScrollFreeze(0, 1);
        ImGui::TableSetupColumn("Name", ImGuiTableColumnFlags_WidthStretch);
        ImGui::TableSetupColumn("Type", ImGuiTableColumnFlags_WidthFixed,
                                72.0f * editorui::EditorTheme::Get().GetScale());
        ImGui::TableHeadersRow();
        ImGui::TableNextRow();
        ImGui::TableNextColumn();
        m_root = m_session->GetName();
        m_root += m_session->GetFile().empty() ? "" : ".rscene";
        editorui::IconItem(editorui::Icon::ChevronDown, ImGui::GetFontSize());
        ImGui::SameLine();
        editorui::IconItem(editorui::Icon::Scene, ImGui::GetFontSize());
        ImGui::SameLine();
        ImGui::TextUnformatted(m_root.c_str());
        // The alive ones are first, in the order of their creation while none is destroyed.
        int number = 0;
        for (std::size_t i = 0; i < entities.free_list(); ++i)
        {
            const engine::Entity entity = entities.data()[i];
            const Kind kind = GetKind(registry, entity);
            // Those without name are shown by their kind.
            ++number;
            char fallback[64];
            const char* label = fallback;
            const engine::NameComponent* const name = registry.try_get<engine::NameComponent>(entity);
            if (name != nullptr && !name->m_name.empty())
            {
                label = name->m_name.c_str();
            }
            else
            {
                std::snprintf(fallback, sizeof(fallback), "%s %d", kind.name, number);
            }
            if (!editorui::MatchesSearch(label, m_search))
            {
                continue;
            }
            ImGui::TableNextRow();
            ImGui::TableNextColumn();
            ImGui::Indent();
            editorui::IconItem(kind.icon, ImGui::GetFontSize());
            ImGui::SameLine();
            ImGui::TextUnformatted(label);
            ImGui::Unindent();
            ImGui::TableNextColumn();
            editorui::MutedText(kind.type);
        }
        ImGui::EndTable();
    }
    ImGui::Text("%zu entities", static_cast<std::size_t>(entities.free_list()));
}

} // namespace reality::editor
