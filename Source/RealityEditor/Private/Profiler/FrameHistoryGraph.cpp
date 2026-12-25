#include "Profiler/FrameHistoryGraph.h"

#include <RealityEditor/Profiler/FrameHistory.h>
#include <RealityEditorUI/Theme/EditorTheme.h>

#include <algorithm>
#include <array>
#include <cstdio>

namespace reality::editor
{
namespace
{

constexpr float kHeadroom = 1.15f; // Of the axis over the largest value.

} // namespace

void FrameHistoryGraph::Draw(std::span<const Line> lines, float target, const ImVec2& size)
{
    const editorui::EditorTheme& theme = editorui::EditorTheme::Get();
    const editorui::EditorPalette& palette = theme.GetPalette();
    const float scale = theme.GetScale();
    const ImVec2 min = ImGui::GetCursorScreenPos();
    const ImVec2 max(min.x + size.x, min.y + size.y);
    ImGui::Dummy(size);
    if (!ImGui::IsItemVisible())
    {
        return;
    }
    float top = target;
    for (const Line& line : lines)
    {
        top = std::max(top, line.m_history->GetMax());
    }
    top *= kHeadroom;
    const auto toY = [&](float milliseconds) { return max.y - milliseconds / top * size.y; };

    ImDrawList& drawList = *ImGui::GetWindowDrawList();
    drawList.AddRectFilled(min, max, ImGui::GetColorU32(palette.frameBg), theme.GetMetrics().frameRounding);
    drawList.PushClipRect(min, max, true);
    const float targetY = toY(target);
    const float dash = 4.0f * scale;
    for (float x = min.x; x < max.x; x += dash * 2.0f)
    {
        drawList.AddLine(ImVec2(x, targetY), ImVec2(x + dash, targetY), ImGui::GetColorU32(palette.textMuted), scale);
    }
    std::array<ImVec2, FrameHistory::kCapacity> points;
    const float step = size.x / static_cast<float>(FrameHistory::kCapacity - 1);
    for (const Line& line : lines)
    {
        const std::size_t count = line.m_history->GetCount();
        for (std::size_t i = 0; i < count; ++i)
        {
            points[i] = ImVec2(max.x - static_cast<float>(count - 1 - i) * step, toY(line.m_history->Get(i)));
        }
        if (count > 1)
        {
            drawList.AddPolyline(points.data(), static_cast<int>(count), ImGui::GetColorU32(line.m_color), 0,
                                 1.5f * scale);
        }
    }
    char text[32];
    std::snprintf(text, sizeof(text), "%.1f ms", static_cast<double>(target));
    const float line = ImGui::GetTextLineHeight();
    // Under the dashes, or over them if it does not fit.
    const float textY = targetY + line < max.y ? targetY : targetY - line;
    drawList.AddText(ImVec2(min.x + 4.0f * scale, textY), ImGui::GetColorU32(palette.textMuted), text);
    drawList.PopClipRect();
}

} // namespace reality::editor
