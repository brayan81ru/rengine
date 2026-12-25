#include <RealityEditor/Assets/AssetPicker.h>

#include <RealityEditor/Assets/AssetCatalog.h>
#include <RealityEditor/Assets/AssetDragPayload.h>
#include <RealityEditor/Assets/AssetPresentation.h>
#include <RealityEditorUI/Icons/IconDrawing.h>
#include <RealityEditorUI/Widgets/SearchField.h>

#include <imgui.h>

#include <cinttypes>
#include <cstdio>

namespace reality::editor
{
namespace
{

// An edit of a single step.
editorui::EditResult Once() noexcept
{
    return {.started = true, .changed = true, .finished = true, .changedComponents = 0xFF};
}

} // namespace

void AssetPicker::Describe(const AssetCatalog& catalog, core::AssetId asset, char* text, std::size_t size) noexcept
{
    if (asset.m_value == 0)
    {
        std::snprintf(text, size, "None");
    }
    else if (const AssetCatalogEntry* const entry = catalog.Find(asset))
    {
        std::snprintf(text, size, "%s", entry->m_name.c_str());
    }
    else
    {
        std::snprintf(text, size, "%s 0x%016" PRIX64, catalog.GetGeneration() == 0 ? "Asset" : "Missing",
                      static_cast<std::uint64_t>(asset.m_value));
    }
}

editorui::EditResult AssetPicker::Draw(core::AssetId& asset, core::AssetType type, bool isMixed)
{
    editorui::EditResult result;
    char name[128] = "\xE2\x80\x94";
    if (!isMixed)
    {
        Describe(m_catalog, asset, name, sizeof(name));
    }
    const AssetCatalogEntry* const current = isMixed ? nullptr : m_catalog.Find(asset);
    const float frame = ImGui::GetFrameHeight();
    const float width = ImGui::CalcItemWidth();
    const ImVec2 position = ImGui::GetCursorScreenPos();

    ImGui::SetNextItemWidth(width);
    if (ImGui::Button("##Value", ImVec2(width, frame)))
    {
        m_query = {};
        m_query.m_type = type;
        m_query.m_isFlat = true;
        ImGui::OpenPopup("##PickAsset");
    }
    if (current != nullptr && ImGui::IsItemHovered())
    {
        ImGui::SetTooltip("%s", current->m_path.c_str());
    }
    if (ImGui::BeginDragDropTarget())
    {
        // Another type is refused before it is accepted, so that it is not highlighted.
        const ImGuiPayload* const dragged = ImGui::GetDragDropPayload();
        if (dragged != nullptr && dragged->IsDataType(AssetDragPayload::kName))
        {
            const auto payload = *static_cast<const AssetDragPayload*>(dragged->Data);
            if ((type == core::AssetType::Unknown || payload.m_type == type)
                && ImGui::AcceptDragDropPayload(AssetDragPayload::kName) != nullptr)
            {
                asset = payload.m_id;
                result = Once();
            }
        }
        ImGui::EndDragDropTarget();
    }
    ImDrawList& drawList = *ImGui::GetWindowDrawList();
    const float padding = ImGui::GetStyle().FramePadding.x;
    const float icon = ImGui::GetTextLineHeight();
    const core::AssetType shown = current != nullptr ? current->m_type : type;
    editorui::DrawIcon(drawList, AssetPresentation::GetIcon(shown),
                       ImVec2(position.x + padding, position.y + (frame - icon) * 0.5f), icon,
                       ImGui::GetColorU32(AssetPresentation::GetColor(shown)));
    const ImVec4 clip(position.x, position.y, position.x + width - padding, position.y + frame);
    drawList.AddText(ImGui::GetFont(), ImGui::GetFontSize(),
                     ImVec2(position.x + padding * 2.0f + icon, position.y + ImGui::GetStyle().FramePadding.y),
                     ImGui::GetColorU32(current != nullptr || asset.m_value == 0 || isMixed ? ImGuiCol_Text
                                                                                           : ImGuiCol_TextDisabled),
                     name, nullptr, 0.0f, &clip);

    if (ImGui::BeginPopup("##PickAsset"))
    {
        if (DrawList(asset, type))
        {
            result = Once();
            ImGui::CloseCurrentPopup();
        }
        ImGui::EndPopup();
    }
    return result;
}

bool AssetPicker::DrawList(core::AssetId& asset, core::AssetType type)
{
    const float scale = ImGui::GetFontSize() / 15.0f;
    if (ImGui::IsWindowAppearing())
    {
        ImGui::SetKeyboardFocusHere();
    }
    ImGui::SetNextItemWidth(320.0f * scale);
    editorui::SearchField("##PickSearch", m_query.m_search, "Search assets...");
    bool isChosen = false;
    if (ImGui::BeginChild("##PickItems", ImVec2(320.0f * scale, 260.0f * scale)))
    {
        if (ImGui::Selectable("None", asset.m_value == 0, ImGuiSelectableFlags_DontClosePopups))
        {
            asset = {};
            isChosen = true;
        }
        const AssetCatalogData& data = m_catalog.GetData();
        const auto& items = m_listing.Update(data, m_catalog.GetGeneration(), m_query);
        ImGuiListClipper clipper;
        clipper.Begin(static_cast<int>(items.size()));
        while (clipper.Step())
        {
            for (int i = clipper.DisplayStart; i < clipper.DisplayEnd; ++i)
            {
                const AssetCatalogEntry& entry = data.m_entries[items[static_cast<std::size_t>(i)].m_index];
                ImGui::PushID(entry.m_path.c_str());
                ImGui::BeginDisabled(!entry.m_isCooked);
                editorui::IconItem(AssetPresentation::GetIcon(entry.m_type), ImGui::GetTextLineHeight(),
                                   AssetPresentation::GetColor(entry.m_type));
                ImGui::SameLine();
                if (ImGui::Selectable(entry.m_name.c_str(), entry.m_id == asset, ImGuiSelectableFlags_DontClosePopups))
                {
                    asset = entry.m_id;
                    isChosen = true;
                }
                ImGui::SameLine();
                ImGui::TextDisabled("%s", entry.m_isCooked ? entry.m_folder.c_str() : "not cooked yet");
                ImGui::EndDisabled();
                ImGui::PopID();
            }
        }
        if (items.empty())
        {
            ImGui::TextDisabled(type == core::AssetType::Unknown ? "No assets." : "No %s assets.",
                                AssetPresentation::GetTypeName(type));
        }
    }
    ImGui::EndChild();
    return isChosen;
}

} // namespace reality::editor
