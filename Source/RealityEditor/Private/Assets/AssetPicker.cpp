#include <RealityEditor/Assets/AssetPicker.h>

#include <RealityEditor/Assets/AssetCardDrawing.h>
#include <RealityEditor/Assets/AssetCatalog.h>
#include <RealityEditor/Assets/AssetDrag.h>
#include <RealityEditor/Assets/AssetDragPayload.h>
#include <RealityEditor/Assets/AssetPresentation.h>
#include <RealityEditor/Thumbnails/AssetThumbnails.h>
#include <RealityEditorUI/Icons/IconDrawing.h>
#include <RealityEditorUI/Widgets/IconButton.h>
#include <RealityEditorUI/Widgets/SearchField.h>

#include <imgui.h>
#include <imgui_internal.h>

#include <cinttypes>
#include <algorithm>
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

AssetAssignment AssetPicker::CheckAssign(const AssetCatalogEntry* selected, core::AssetType type,
                                         core::AssetId current) noexcept
{
    if (selected == nullptr)
    {
        return AssetAssignment::NothingSelected;
    }
    if (type != core::AssetType::Unknown && selected->m_type != type)
    {
        return AssetAssignment::WrongType;
    }
    if (!selected->m_isCooked)
    {
        return AssetAssignment::NotCooked;
    }
    return selected->m_id == current ? AssetAssignment::AlreadyAssigned : AssetAssignment::Possible;
}

const AssetCatalogEntry* AssetPicker::FindSelected()
{
    const std::string_view path = m_browser.m_selected ? m_browser.m_selected() : std::string_view{};
    const std::vector<AssetCatalogEntry>& entries = m_catalog.GetData().m_entries;
    if (path != m_selectedPath || m_catalog.GetGeneration() != m_selectedGeneration)
    {
        m_selectedPath = path;
        m_selectedGeneration = m_catalog.GetGeneration();
        const auto found = std::ranges::find(entries, path, &AssetCatalogEntry::m_path);
        m_selectedIndex = static_cast<std::size_t>(found - entries.begin());
    }
    return m_selectedIndex < entries.size() ? &entries[m_selectedIndex] : nullptr;
}

// Assign, show and clear, in the order of the previous editor of the author (C) Brayan Rivas.
bool AssetPicker::DrawTools(core::AssetId& asset, core::AssetType type, bool isMixed, bool canBeNone,
                            bool isInherited)
{
    bool isChanged = false;
    const char* const kind = type == core::AssetType::Unknown ? "asset" : AssetPresentation::GetTypeName(type);
    const bool isReadOnly = (ImGui::GetCurrentContext()->CurrentItemFlags & ImGuiItemFlags_Disabled) != 0;
    const AssetCatalogEntry* const selected = FindSelected();
    const AssetAssignment assignment = CheckAssign(selected, type, isMixed || isInherited ? core::AssetId{} : asset);
    char tooltip[192];
    switch (assignment)
    {
    case AssetAssignment::Possible:
        std::snprintf(tooltip, sizeof(tooltip), "Assign selected %s: %s", kind, selected->m_name.c_str());
        break;
    case AssetAssignment::NothingSelected:
        std::snprintf(tooltip, sizeof(tooltip), "Select a compatible %s in the Assets panel to assign it here", kind);
        break;
    case AssetAssignment::WrongType:
        std::snprintf(tooltip, sizeof(tooltip), "%s is a %s: this field takes a %s", selected->m_name.c_str(),
                      AssetPresentation::GetTypeName(selected->m_type), kind);
        break;
    case AssetAssignment::NotCooked:
        std::snprintf(tooltip, sizeof(tooltip), "%s is not cooked yet", selected->m_name.c_str());
        break;
    case AssetAssignment::AlreadyAssigned:
        std::snprintf(tooltip, sizeof(tooltip), "%s is already assigned", selected->m_name.c_str());
        break;
    }
    ImGui::SameLine();
    ImGui::BeginDisabled(assignment != AssetAssignment::Possible);
    if (editorui::IconButton("##Assign", editorui::Icon::ArrowLeft, tooltip))
    {
        asset = selected->m_id;
        isChanged = true;
    }
    ImGui::EndDisabled();

    const AssetCatalogEntry* const current = isMixed ? nullptr : m_catalog.Find(asset);
    if (current != nullptr)
    {
        std::snprintf(tooltip, sizeof(tooltip), "Show %s in Assets: %s", kind, current->m_name.c_str());
    }
    else
    {
        std::snprintf(tooltip, sizeof(tooltip), "%s",
                      asset.m_value == 0 || isMixed ? "No asset assigned" : "The assigned asset is missing");
    }
    ImGui::SameLine();
    // Looking changes nothing: enabled in a read only field too.
    const bool isReenabled = isReadOnly && current != nullptr;
    if (isReenabled)
    {
        ImGui::BeginDisabledOverrideReenable();
    }
    ImGui::BeginDisabled(current == nullptr);
    if (editorui::IconButton("##Reveal", editorui::Icon::Search, tooltip) && m_browser.m_reveal)
    {
        m_browser.m_reveal(current->m_path);
    }
    ImGui::EndDisabled();
    if (isReenabled)
    {
        ImGui::EndDisabledOverrideReenable();
    }

    const bool canClear = canBeNone && !isInherited && (isMixed || asset.m_value != 0);
    ImGui::SameLine();
    ImGui::BeginDisabled(!canClear);
    if (editorui::IconButton("##Clear", editorui::Icon::Close,
                             !canBeNone          ? "This field needs an asset"
                             : canClear          ? "Clear asset"
                             : isInherited       ? "The one of the mesh"
                                                 : "No asset assigned"))
    {
        asset = {};
        isChanged = true;
    }
    ImGui::EndDisabled();
    return isChanged;
}

editorui::EditResult AssetPicker::Draw(core::AssetId& asset, core::AssetType type, bool isMixed, bool canBeNone,
                                       bool isInherited)
{
    editorui::EditResult result;
    char name[128] = "\xE2\x80\x94";
    if (!isMixed)
    {
        Describe(m_catalog, asset, name, sizeof(name));
    }
    const AssetCatalogEntry* const current = isMixed ? nullptr : m_catalog.Find(asset);
    const float frame = ImGui::GetFrameHeight();
    const bool hasTools = static_cast<bool>(m_browser.m_reveal);
    const float tools = hasTools ? 3.0f * (frame + ImGui::GetStyle().ItemSpacing.x) : 0.0f;
    const float width = std::max(ImGui::CalcItemWidth() - tools, 48.0f);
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
        if (const AssetDragPayload* const dragged = AssetDrag::Get())
        {
            const AssetCatalogEntry* const entry = m_catalog.Find(dragged->m_id);
            char hint[96];
            if ((ImGui::GetCurrentContext()->CurrentItemFlags & ImGuiItemFlags_Disabled) != 0)
            {
                AssetDrag::Reject("this field is read only");
            }
            else if (type != core::AssetType::Unknown && dragged->m_type != type)
            {
                std::snprintf(hint, sizeof(hint), "this field takes a %s", AssetPresentation::GetTypeName(type));
                AssetDrag::Reject(hint);
            }
            else if (entry != nullptr && !entry->m_isCooked)
            {
                AssetDrag::Reject("it is not cooked yet");
            }
            else if (AssetDrag::Accept(dragged->m_count > 1 ? "Assign this one only" : "Assign"))
            {
                asset = dragged->m_id;
                result = Once();
            }
        }
        ImGui::EndDragDropTarget();
    }
    ImDrawList& drawList = *ImGui::GetWindowDrawList();
    const float padding = ImGui::GetStyle().FramePadding.x;
    const float icon = ImGui::GetTextLineHeight();
    const core::AssetType shown = current != nullptr ? current->m_type : type;
    const ThumbnailView thumbnail =
        current != nullptr && m_thumbnails != nullptr ? m_thumbnails->Get(*current) : ThumbnailView{};
    AssetCardDrawing::DrawImage(drawList, thumbnail, AssetPresentation::GetIcon(shown),
                                ImGui::GetColorU32(AssetPresentation::GetColor(shown)),
                                ImVec2(position.x + padding, position.y + (frame - icon) * 0.5f), icon);
    const ImVec4 clip(position.x, position.y, position.x + width - padding, position.y + frame);
    drawList.AddText(ImGui::GetFont(), ImGui::GetFontSize(),
                     ImVec2(position.x + padding * 2.0f + icon, position.y + ImGui::GetStyle().FramePadding.y),
                     ImGui::GetColorU32((current != nullptr && !isInherited) || asset.m_value == 0 || isMixed
                                            ? ImGuiCol_Text
                                            : ImGuiCol_TextDisabled),
                     name, nullptr, 0.0f, &clip);

    if (ImGui::BeginPopup("##PickAsset"))
    {
        if (DrawList(asset, type, canBeNone))
        {
            result = Once();
            ImGui::CloseCurrentPopup();
        }
        ImGui::EndPopup();
    }
    if (hasTools && DrawTools(asset, type, isMixed, canBeNone, isInherited))
    {
        result = Once();
    }
    return result;
}

bool AssetPicker::DrawList(core::AssetId& asset, core::AssetType type, bool canBeNone)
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
        if (canBeNone && ImGui::Selectable("None", asset.m_value == 0, ImGuiSelectableFlags_DontClosePopups))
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
                const float side = ImGui::GetTextLineHeight();
                AssetCardDrawing::DrawImage(
                    *ImGui::GetWindowDrawList(),
                    m_thumbnails != nullptr ? m_thumbnails->Get(entry) : ThumbnailView{},
                    AssetPresentation::GetIcon(entry.m_type),
                    ImGui::GetColorU32(AssetPresentation::GetColor(entry.m_type)), ImGui::GetCursorScreenPos(), side);
                ImGui::Dummy(ImVec2(side, side));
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
