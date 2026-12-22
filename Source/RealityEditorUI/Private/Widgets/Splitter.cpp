#include <RealityEditorUI/Widgets/Splitter.h>

#include "EditTracker.h"

#include <RealityEditorUI/Theme/EditorTheme.h>
#include <RealityEditorUI/Widgets/SplitterHandle.h>

#include <imgui_internal.h>

#include <algorithm>

namespace reality::editorui
{

EditResult Splitter(const char* id, SplitterAxis axis, SplitterSide side, float& size, float minimum, float maximum,
                    float length)
{
    const EditorTheme& theme = EditorTheme::Get();
    const bool isVertical = axis == SplitterAxis::Vertical;
    const float thickness = theme.GetMetrics().splitterSize;
    const ImVec2 available = ImGui::GetContentRegionAvail();
    const float along = std::max(length > 0.0f ? length : isVertical ? available.y : available.x, 1.0f);

    ImGui::PushID(id);
    const ImGuiID buttonId = ImGui::GetID("##Splitter");
    const ImGuiID startKey = ImGui::GetID("##Start");
    EditTracker tracker(buttonId);
    ImGui::InvisibleButton("##Splitter", isVertical ? ImVec2(thickness, along) : ImVec2(along, thickness));
    ImGui::PopID();

    const bool isActive = ImGui::IsItemActive();
    const bool isHovered = ImGui::IsItemHovered();
    if (isActive || isHovered)
    {
        ImGui::SetMouseCursor(isVertical ? ImGuiMouseCursor_ResizeEW : ImGuiMouseCursor_ResizeNS);
    }
    bool isChanged = false;
    if (ImGui::IsItemActivated())
    {
        ImGui::GetStateStorage()->SetFloat(startKey, size);
    }
    if (isActive)
    {
        // From the size at the start of the drag, so that the limits do not make it drift from the mouse.
        const float start = ImGui::GetStateStorage()->GetFloat(startKey, size);
        const ImVec2 drag = ImGui::GetMouseDragDelta(ImGuiMouseButton_Left, 0.0f);
        const float delta = (isVertical ? drag.x : drag.y) * (side == SplitterSide::Before ? 1.0f : -1.0f);
        if (delta != 0.0f || size != start)
        {
            const float result = std::max(minimum, std::min(start + delta, maximum));
            isChanged = result != size;
            size = result;
        }
    }

    if (ImGui::IsItemVisible())
    {
        const ImVec2 min = ImGui::GetItemRectMin();
        const ImVec2 max = ImGui::GetItemRectMax();
        ImDrawList& drawList = *ImGui::GetWindowDrawList();
        // A solid dark gutter frames the two parts.
        drawList.AddRectFilled(min, max, ImGui::GetColorU32(theme.GetPalette().windowBg));
        DrawSplitterHandle(drawList, axis, min, max,
                           isActive    ? SplitterState::Active
                           : isHovered ? SplitterState::Hovered
                                       : SplitterState::Idle);
    }
    return tracker.Finish(isActive, isChanged, 1, false);
}

} // namespace reality::editorui
