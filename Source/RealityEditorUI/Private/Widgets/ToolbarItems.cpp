#include <RealityEditorUI/Widgets/ToolbarItems.h>

#include <RealityEditorUI/Theme/EditorTheme.h>

#include <imgui_internal.h>

namespace reality::editorui
{
namespace
{

// The values of the previous editor of the author (C) Brayan Rivas, at 100 %.
constexpr float kSeparatorSpacing = 8.0f;
constexpr float kSeparatorWidth = 11.0f;
constexpr float kSeparatorMargin = 4.0f;

} // namespace

void ToolbarText(const char* text, bool isMuted)
{
    if (text == nullptr || text[0] == '\0')
    {
        return;
    }
    const EditorPalette& palette = EditorTheme::Get().GetPalette();
    const float height = ImGui::GetFrameHeight();
    const ImVec2 position = ImGui::GetCursorScreenPos();
    const ImVec2 textSize = ImGui::CalcTextSize(text);
    ImGui::GetWindowDrawList()->AddText(ImVec2(position.x, position.y + (height - textSize.y) * 0.5f),
                                        ImGui::GetColorU32(isMuted ? palette.textMuted : palette.text), text);
    ImGui::LogRenderedText(&position, text); // Drawn by hand: the log of Dear ImGui would miss it.
    ImGui::Dummy(ImVec2(textSize.x, height));
}

void ToolbarBadge(const char* text, const ImVec4& color)
{
    if (text == nullptr || text[0] == '\0')
    {
        return;
    }
    const EditorMetrics& metrics = EditorTheme::Get().GetMetrics();
    const float height = ImGui::GetFrameHeight();
    const ImVec2 textSize = ImGui::CalcTextSize(text);
    const ImVec2 position = ImGui::GetCursorScreenPos();
    const ImVec2 size(textSize.x + metrics.badgePaddingX * 2.0f, height);
    ImDrawList& drawList = *ImGui::GetWindowDrawList();
    drawList.AddRectFilled(position, ImVec2(position.x + size.x, position.y + size.y),
                           ImGui::GetColorU32(ImVec4(color.x, color.y, color.z, 0.16f)), metrics.badgeRounding);
    drawList.AddText(ImVec2(position.x + metrics.badgePaddingX, position.y + (height - textSize.y) * 0.5f),
                     ImGui::GetColorU32(color), text);
    ImGui::Dummy(size);
}

void ToolbarSeparator()
{
    const EditorTheme& theme = EditorTheme::Get();
    const float scale = theme.GetScale();
    const ImVec4& muted = theme.GetPalette().textMuted;
    const float height = ImGui::GetFrameHeight();

    ImGui::SameLine(0.0f, kSeparatorSpacing * scale);
    const ImVec2 position = ImGui::GetCursorScreenPos();
    const float x = position.x + scale;
    ImGui::GetWindowDrawList()->AddLine(ImVec2(x, position.y + kSeparatorMargin * scale),
                                        ImVec2(x, position.y + height - kSeparatorMargin * scale),
                                        ImGui::GetColorU32(ImVec4(muted.x, muted.y, muted.z, 0.45f)), scale);
    ImGui::Dummy(ImVec2(kSeparatorWidth * scale, height));
    ImGui::SameLine(0.0f, kSeparatorSpacing * scale);
}

} // namespace reality::editorui
