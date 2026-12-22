#include <RealityEditorUI/Widgets/SplitterHandle.h>

#include <RealityEditorUI/Theme/EditorTheme.h>

#include <algorithm>

namespace reality::editorui
{

// Ported from the previous editor of the author (C) Brayan Rivas.
void DrawSplitterHandle(ImDrawList& drawList, SplitterAxis axis, ImVec2 min, ImVec2 max, SplitterState state)
{
    const EditorTheme& theme = EditorTheme::Get();
    const EditorPalette& palette = theme.GetPalette();
    const EditorMetrics& metrics = theme.GetMetrics();
    const bool isVertical = axis == SplitterAxis::Vertical;
    const float across = isVertical ? max.x - min.x : max.y - min.y;
    const float along = isVertical ? max.y - min.y : max.x - min.x;
    if (state == SplitterState::Idle || across <= 0.0f || along <= 0.0f)
    {
        return;
    }

    // Both rectangles are built as (across, along) around the center of the gutter.
    const ImVec2 center((min.x + max.x) * 0.5f, (min.y + max.y) * 0.5f);
    const auto point = [&](float sideways, float lengthways) {
        return isVertical ? ImVec2(center.x + sideways, center.y + lengthways)
                          : ImVec2(center.x + lengthways, center.y + sideways);
    };
    const bool isActive = state == SplitterState::Active;
    const float thickness =
        std::min(isActive ? metrics.splitterLineActiveThickness : metrics.splitterLineThickness, across);
    const float inset = std::min(metrics.splitterLineInset, along * 0.25f);
    const float half = along * 0.5f - inset;
    ImVec4 line = isActive ? palette.accentHovered : palette.accent;
    line.w *= isActive ? 1.0f : 0.65f;
    drawList.AddRectFilled(point(-thickness * 0.5f, -half), point(thickness * 0.5f, half), ImGui::GetColorU32(line),
                           metrics.splitterLineActiveThickness);

    if (metrics.splitterGripLength >= along - inset * 2.0f)
    {
        return;
    }
    const float grip = metrics.splitterGripLength * 0.5f;
    drawList.AddRectFilled(point(-across * 0.5f, -grip), point(across * 0.5f, grip),
                           ImGui::GetColorU32(isActive ? palette.accentHovered : palette.borderStrong),
                           metrics.splitterSize * 0.5f);
    for (int dot = -1; dot <= 1; ++dot)
    {
        drawList.AddCircleFilled(point(0.0f, static_cast<float>(dot) * metrics.splitterGripDot * 3.0f),
                                 metrics.splitterGripDot,
                                 ImGui::GetColorU32(isActive ? palette.textOnAccent : palette.text));
    }
}

} // namespace reality::editorui
