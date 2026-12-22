#include <RealityEditorUI/Widgets/SearchField.h>

#include "TextEditing.h"

#include <RealityEditorUI/Icons/IconDrawing.h>
#include <RealityEditorUI/Theme/EditorTheme.h>

#include <imgui_internal.h>

#include <algorithm>

namespace reality::editorui
{
namespace
{

char ToLowerAscii(char character) noexcept
{
    return character >= 'A' && character <= 'Z' ? static_cast<char>(character - 'A' + 'a') : character;
}

} // namespace

// The look of the previous editor of the author (C) Brayan Rivas.
bool SearchField(const char* id, std::string& query, const char* hint)
{
    const EditorTheme& theme = EditorTheme::Get();
    const ImGuiStyle& style = ImGui::GetStyle();
    const float inset = theme.GetMetrics().innerSpacingX;
    const float side = ImGui::GetFrameHeight() * 0.62f;

    ImGui::PushID(id);
    const ImGuiID inputId = ImGui::GetID("##Query");
    const bool wasActive = ImGui::GetActiveID() == inputId;
    const bool wasEmpty = query.empty();
    ImGui::PushStyleVar(ImGuiStyleVar_FramePadding,
                        ImVec2(style.FramePadding.x + side + inset, style.FramePadding.y));
    bool isChanged = InputString("##Query", hint, query);
    ImGui::PopStyleVar();

    const ImVec2 min = ImGui::GetItemRectMin();
    const ImVec2 max = ImGui::GetItemRectMax();
    const float top = min.y + (max.y - min.y - side) * 0.5f;
    bool isCleared = wasActive && ImGui::IsKeyPressed(ImGuiKey_Escape, false);
    if (ImGui::IsItemVisible())
    {
        ImDrawList& drawList = *ImGui::GetWindowDrawList();
        DrawIcon(drawList, Icon::Search, ImVec2(min.x + inset, top), side,
                 ImGui::GetColorU32(theme.GetPalette().textMuted));
        if (!query.empty())
        {
            // Not an item: it lies inside the input, which would hide it from the mouse while it has the focus.
            const ImVec2 clearMin(max.x - side - inset, top);
            const bool isHovered = ImGui::IsWindowHovered(ImGuiHoveredFlags_AllowWhenBlockedByActiveItem)
                                   && ImGui::IsMouseHoveringRect(clearMin, ImVec2(clearMin.x + side, top + side))
                                   && (ImGui::GetCurrentContext()->CurrentItemFlags & ImGuiItemFlags_Disabled) == 0;
            DrawIcon(drawList, Icon::Close, clearMin, side,
                     ImGui::GetColorU32(isHovered ? theme.GetPalette().text : theme.GetPalette().textMuted));
            if (isHovered)
            {
                ImGui::SetMouseCursor(ImGuiMouseCursor_Arrow);
                isCleared |= ImGui::IsMouseClicked(ImGuiMouseButton_Left);
            }
        }
    }
    if (isCleared)
    {
        query.clear();
        if (ImGui::GetActiveID() == inputId)
        {
            ImGui::ClearActiveID();
        }
        DiscardDeactivatedText(inputId);
        isChanged = !wasEmpty;
    }
    ImGui::PopID();
    return isChanged;
}

bool MatchesSearch(std::string_view text, std::string_view query) noexcept
{
    return query.empty()
           || std::search(text.begin(), text.end(), query.begin(), query.end(),
                          [](char left, char right) { return ToLowerAscii(left) == ToLowerAscii(right); })
                  != text.end();
}

} // namespace reality::editorui
