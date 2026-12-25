#include <RealityEditor/Assets/SceneOpenDialog.h>

#include <RealityCore/Platform/Paths.h>
#include <RealityEditor/Assets/AssetCatalog.h>
#include <RealityEditor/Assets/AssetPresentation.h>
#include <RealityEditorUI/Dialogs/DialogManager.h>
#include <RealityEditorUI/Icons/IconDrawing.h>
#include <RealityEditorUI/Theme/EditorTheme.h>
#include <RealityEditorUI/Widgets/Button.h>
#include <RealityEditorUI/Widgets/SearchField.h>

#include <imgui.h>

#include <utility>

namespace reality::editor
{

SceneOpenDialog::SceneOpenDialog(AssetCatalog& catalog, editorui::DialogManager& dialogs,
                                 std::function<void(const std::filesystem::path&)> open)
    : m_catalog(catalog)
    , m_dialogs(dialogs)
    , m_open(std::move(open))
{
}

void SceneOpenDialog::Show()
{
    m_catalog.Refresh();
    m_query = {};
    m_query.m_type = core::AssetType::Scene;
    m_query.m_isFlat = true;
    m_dialogs.ShowCustom("Open Scene", [this] { Draw(); });
}

void SceneOpenDialog::Draw()
{
    const float scale = editorui::EditorTheme::Get().GetScale();
    ImGui::SetNextItemWidth(-FLT_MIN);
    editorui::SearchField("##SceneSearch", m_query.m_search, "Search scenes...");
    const AssetCatalogData& data = m_catalog.GetData();
    const auto& items = m_listing.Update(data, m_catalog.GetGeneration(), m_query);
    const AssetCatalogEntry* chosen = nullptr;
    if (ImGui::BeginChild("##Scenes", ImVec2(0.0f, 240.0f * scale), ImGuiChildFlags_Borders))
    {
        for (const AssetListItem& item : items)
        {
            const AssetCatalogEntry& entry = data.m_entries[item.m_index];
            if (entry.m_file.empty())
            {
                continue;
            }
            ImGui::PushID(entry.m_path.c_str());
            editorui::IconItem(editorui::Icon::Scene, ImGui::GetTextLineHeight(),
                               AssetPresentation::GetColor(entry.m_type));
            ImGui::SameLine();
            if (ImGui::Selectable(entry.m_name.c_str(), false, ImGuiSelectableFlags_DontClosePopups))
            {
                chosen = &entry;
            }
            ImGui::SameLine();
            ImGui::TextDisabled("%s", entry.m_path.c_str());
            ImGui::PopID();
        }
        if (items.empty())
        {
            ImGui::TextDisabled(m_catalog.IsScanning() ? "Scanning..." : "No scenes in the project.");
        }
    }
    ImGui::EndChild();
    if (chosen != nullptr)
    {
        m_dialogs.CloseCurrent();
        m_open(chosen->m_file);
    }
    if (editorui::Button("Open by path..."))
    {
        m_dialogs.CloseCurrent();
        m_dialogs.ShowPrompt({.title = "Open Scene", .label = "File (.rscene)", .confirmLabel = "Open"},
                             [this](const std::string& value) {
                                 if (const auto file = core::Paths::FromUtf8(value))
                                 {
                                     m_open(*file);
                                 }
                             });
    }
}

} // namespace reality::editor
