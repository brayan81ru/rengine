#include <RealityEditorUI/Widgets/ComboField.h>

#include "FieldDrawing.h"

#include <RealityEditorUI/Icons/IconDrawing.h>
#include <RealityEditorUI/Theme/EditorTheme.h>

#include <imgui.h>

#include <algorithm>

namespace reality::editorui
{

// The look of the previous editor of the author (C) Brayan Rivas: a chevron instead of the button of Dear ImGui.
EditResult ComboField(const char* id, std::optional<std::size_t>& selected, std::span<const char* const> items,
                      bool isMixed)
{
    const bool isKnown = selected && *selected < items.size();
    const char* const preview = isMixed ? kMixedText : isKnown ? items[*selected] : "(unknown)";

    EditResult result;
    ImGui::PushID(id);
    ImDrawList& drawList = *ImGui::GetWindowDrawList(); // Of the field: the list is a window of its own.
    const bool isOpen = ImGui::BeginCombo("##Value", preview, ImGuiComboFlags_NoArrowButton);
    // The last item is the field until something is submitted in the list.
    const ImVec2 min = ImGui::GetItemRectMin();
    const ImVec2 size = ImGui::GetItemRectSize();
    const bool isVisible = ImGui::IsItemVisible();
    if (isOpen)
    {
        for (std::size_t index = 0; index < items.size(); ++index)
        {
            ImGui::PushID(static_cast<int>(index));
            const bool isCurrent = !isMixed && selected == index;
            if (ImGui::Selectable(items[index], isCurrent) && !isCurrent)
            {
                selected = index;
                result = {.started = true, .changed = true, .finished = true, .changedComponents = 1};
            }
            if (isCurrent)
            {
                ImGui::SetItemDefaultFocus();
            }
            ImGui::PopID();
        }
        ImGui::EndCombo();
    }
    if (isVisible)
    {
        const EditorTheme& theme = EditorTheme::Get();
        const float side = std::min(size.y * 0.55f, theme.GetMetrics().comboArrowSize);
        DrawIcon(drawList, Icon::ChevronDown,
                 ImVec2(min.x + size.x - side - theme.GetMetrics().innerSpacingX, min.y + (size.y - side) * 0.5f), side,
                 ImGui::GetColorU32(theme.GetPalette().textMuted));
    }
    ImGui::PopID();
    return result;
}

} // namespace reality::editorui
