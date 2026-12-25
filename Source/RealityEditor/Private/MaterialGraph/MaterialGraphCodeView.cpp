#include <RealityEditor/MaterialGraph/MaterialGraphCodeView.h>

#include <RealityAssetMeta/MaterialGraph/CompiledMaterialGraph.h>
#include <RealityEditorUI/Theme/EditorTheme.h>

#include <imgui.h>

#include <algorithm>
#include <string_view>

namespace reality::editor
{

core::NodeId MaterialGraphCodeView::Draw(const assetmeta::CompiledMaterialGraph& graph, core::NodeId active)
{
    const editorui::EditorPalette& palette = editorui::EditorTheme::Get().GetPalette();
    core::NodeId clicked{};
    const float height = std::max(ImGui::GetContentRegionAvail().y, ImGui::GetTextLineHeightWithSpacing() * 18.0f);
    if (ImGui::BeginChild("##GraphCode", ImVec2(0.0f, height), ImGuiChildFlags_Borders,
                          ImGuiWindowFlags_HorizontalScrollbar))
    {
        const std::string_view code = graph.m_hlsl;
        ImDrawList& drawList = *ImGui::GetWindowDrawList();
        std::size_t start = 0;
        for (std::size_t line = 0; start < code.size(); ++line)
        {
            const std::size_t end = std::min(code.find('\n', start), code.size());
            const core::NodeId node = line < graph.m_lineNodes.size() ? graph.m_lineNodes[line] : core::NodeId{};
            const ImVec2 position = ImGui::GetCursorScreenPos();
            if (node && node == active)
            {
                ImVec4 mark = palette.accent;
                mark.w = 0.25f;
                drawList.AddRectFilled(position,
                                       ImVec2(position.x + ImGui::GetWindowWidth() + ImGui::GetScrollX(),
                                              position.y + ImGui::GetTextLineHeight()),
                                       ImGui::ColorConvertFloat4ToU32(mark));
            }
            ImGui::TextDisabled("%3zu", line + 1);
            ImGui::SameLine();
            // A line that no node wrote is of the frame of the shader.
            ImGui::PushStyleColor(ImGuiCol_Text, node ? palette.text : palette.textMuted);
            ImGui::TextUnformatted(code.data() + start, code.data() + end);
            ImGui::PopStyleColor();
            if (node && ImGui::IsItemClicked())
            {
                clicked = node;
            }
            start = end + 1;
        }
    }
    ImGui::EndChild();
    return clicked;
}

} // namespace reality::editor
