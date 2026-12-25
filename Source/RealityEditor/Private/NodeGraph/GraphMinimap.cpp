#include <RealityEditor/NodeGraph/GraphMinimap.h>

#include <RealityEditor/NodeGraph/GraphGeometry.h>
#include <RealityEditor/NodeGraph/GraphSelection.h>
#include <RealityEditor/NodeGraph/GraphViewTransform.h>
#include <RealityEditorUI/Theme/EditorTheme.h>

#include <imgui.h>

#include <algorithm>

namespace reality::editor
{

bool GraphMinimap::Draw(const GraphGeometry& geometry, const GraphSelection& selection, GraphViewTransform& view)
{
    const float scale = editorui::EditorTheme::Get().GetScale();
    const GraphRect& area = view.GetArea();
    const glm::vec2 areaSize = area.GetSize();
    const auto bounds = geometry.GetBounds();
    if (!bounds || areaSize.x < 460.0f * scale || areaSize.y < 280.0f * scale)
    {
        m_isDragging = false;
        return false;
    }
    const editorui::EditorPalette& palette = editorui::EditorTheme::Get().GetPalette();
    const glm::vec2 size = glm::vec2(190.0f, 118.0f) * scale;
    const glm::vec2 max = area.m_max - glm::vec2(10.0f * scale);
    const GraphRect map{max - size, max};

    const float padding = 8.0f * scale;
    const glm::vec2 graphSize = glm::max(bounds->GetSize(), glm::vec2(1.0f));
    const float fit = std::min((size.x - 2.0f * padding) / graphSize.x, (size.y - 2.0f * padding) / graphSize.y);
    const glm::vec2 offset = map.m_min + (size - graphSize * fit) * 0.5f;
    const auto toMap = [&](const glm::vec2& point) {
        const glm::vec2 mapped = offset + (point - bounds->m_min) * fit;
        return ImVec2(mapped.x, mapped.y);
    };

    ImDrawList& drawList = *ImGui::GetWindowDrawList();
    drawList.AddRectFilled(ImVec2(map.m_min.x, map.m_min.y), ImVec2(map.m_max.x, map.m_max.y),
                           ImGui::ColorConvertFloat4ToU32(palette.graphMinimapBg), 4.0f * scale);
    drawList.AddRect(ImVec2(map.m_min.x, map.m_min.y), ImVec2(map.m_max.x, map.m_max.y),
                     ImGui::ColorConvertFloat4ToU32(palette.borderStrong), 4.0f * scale);
    drawList.PushClipRect(ImVec2(map.m_min.x, map.m_min.y), ImVec2(map.m_max.x, map.m_max.y), true);
    for (const GraphGeometry::Node& node : geometry.GetNodes())
    {
        drawList.AddRectFilled(
            toMap(node.m_rect.m_min), toMap(node.m_rect.m_max),
            ImGui::ColorConvertFloat4ToU32(selection.Contains(node.m_node) ? palette.graphSelection
                                                                           : palette.graphMinimapNode),
            1.0f);
    }
    const GraphRect visible = view.GetVisible();
    drawList.AddRect(toMap(visible.m_min), toMap(visible.m_max), ImGui::ColorConvertFloat4ToU32(palette.accent), 2.0f);
    drawList.PopClipRect();

    const ImVec2 mouse = ImGui::GetIO().MousePos;
    const bool isOver = map.Contains({mouse.x, mouse.y}) && ImGui::IsWindowHovered();
    if (isOver && ImGui::IsMouseClicked(ImGuiMouseButton_Left))
    {
        m_isDragging = true;
    }
    m_isDragging = m_isDragging && ImGui::IsMouseDown(ImGuiMouseButton_Left);
    if (m_isDragging)
    {
        view.CenterOn(bounds->m_min + (glm::vec2(mouse.x, mouse.y) - offset) / fit);
    }
    return isOver || m_isDragging;
}

} // namespace reality::editor
