#include <RealityEditor/NodeGraph/NodeAddMenu.h>

#include <RealityCore/NodeGraph/NodeMetadata.h>
#include <RealityCore/NodeGraph/NodeType.h>
#include <RealityEditor/NodeGraph/INodeGraphDocument.h>
#include <RealityEditor/NodeGraph/NodeSearch.h>
#include <RealityEditorUI/Theme/EditorTheme.h>
#include <RealityEditorUI/Widgets/SearchField.h>

#include <imgui.h>

#include <algorithm>
#include <variant>
#include <vector>

namespace reality::editor
{
namespace
{

constexpr const char* kPopup = "##GraphAddNode";

const char* Text(const core::NodeType& type, std::string_view key, const char* otherwise = "") noexcept
{
    const auto found = type.m_metadata.find(key);
    const std::string* const text = found == type.m_metadata.end() ? nullptr : std::get_if<std::string>(&found->second);
    return text != nullptr ? text->c_str() : otherwise;
}

// An entry of the menu. true: chosen.
bool Entry(const core::NodeType& type, bool isHighlighted)
{
    ImGui::PushID(type.m_name.c_str());
    const bool isChosen = ImGui::Selectable(
        Text(type, core::NodeMetadata::kDisplayName, type.m_name.c_str()), isHighlighted);
    ImGui::PopID();
    if (ImGui::IsItemHovered())
    {
        ImGui::SetTooltip("%s", Text(type, core::NodeMetadata::kTooltip));
    }
    return isChosen;
}

} // namespace

void NodeAddMenu::Open(const glm::vec2& position, const std::optional<GraphPinRef>& wire)
{
    m_position = position;
    m_wire = wire;
    m_text.clear();
    m_highlighted = 0;
    m_isOpenWanted = true;
}

const core::NodeType* NodeAddMenu::Draw(const INodeGraphDocument& document)
{
    const bool isAppearing = m_isOpenWanted;
    if (m_isOpenWanted)
    {
        ImGui::OpenPopup(kPopup);
        m_isOpenWanted = false;
    }
    if (!ImGui::BeginPopup(kPopup))
    {
        return nullptr;
    }
    const float width = 240.0f * editorui::EditorTheme::Get().GetScale();
    ImGui::TextDisabled(m_wire ? "Add Connected Node" : "Add Node");
    if (isAppearing || ImGui::IsWindowAppearing())
    {
        ImGui::SetKeyboardFocusHere();
    }
    // Read before the field: it deactivates itself on Enter.
    const bool isEnter = ImGui::IsKeyPressed(ImGuiKey_Enter, false) || ImGui::IsKeyPressed(ImGuiKey_KeypadEnter, false);
    const int step = ImGui::IsKeyPressed(ImGuiKey_DownArrow) ? 1 : ImGui::IsKeyPressed(ImGuiKey_UpArrow) ? -1 : 0;
    ImGui::SetNextItemWidth(width);
    const std::string before = m_text;
    editorui::SearchField("##NodeSearch", m_text, "Search nodes...");
    if (m_text != before)
    {
        m_highlighted = 0;
    }
    ImGui::Separator();

    const core::NodeType* chosen = nullptr;
    const std::vector<const core::NodeType*> found = NodeSearch::Find(document, m_text, m_wire);
    if (found.empty())
    {
        ImGui::TextDisabled("No matching nodes.");
    }
    else if (m_text.empty() && !m_wire)
    {
        // By category, each one a submenu.
        std::vector<std::string_view> categories;
        for (const core::NodeType* const type : found)
        {
            const std::string_view category = Text(*type, core::NodeMetadata::kCategory);
            if (std::ranges::find(categories, category) != categories.end())
            {
                continue;
            }
            categories.push_back(category);
            if (ImGui::BeginMenu(category.data()))
            {
                for (const core::NodeType* const item : found)
                {
                    if (category == Text(*item, core::NodeMetadata::kCategory) && Entry(*item, false))
                    {
                        chosen = item;
                    }
                }
                ImGui::EndMenu();
            }
        }
    }
    else
    {
        const auto count = static_cast<int>(found.size());
        m_highlighted = static_cast<std::size_t>(std::clamp(static_cast<int>(m_highlighted) + step, 0, count - 1));
        if (ImGui::BeginChild("##NodeList", ImVec2(width, width * 1.1f)))
        {
            for (std::size_t i = 0; i < found.size(); ++i)
            {
                if (Entry(*found[i], i == m_highlighted))
                {
                    chosen = found[i];
                }
                if (i == m_highlighted && step != 0)
                {
                    ImGui::SetScrollHereY();
                }
            }
        }
        ImGui::EndChild();
        if (isEnter && !chosen)
        {
            chosen = found[m_highlighted];
        }
    }
    if (chosen != nullptr)
    {
        ImGui::CloseCurrentPopup();
    }
    ImGui::EndPopup();
    return chosen;
}

} // namespace reality::editor
