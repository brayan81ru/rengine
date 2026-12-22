#include <RealityEditorUI/Widgets/TextField.h>

#include "EditTracker.h"
#include "FieldDrawing.h"
#include "TextEditing.h"

#include <imgui_internal.h>

#include <algorithm>

namespace reality::editorui
{
namespace
{

// Whether the input with that id is being used: it has the focus, or its scrollbar is dragged.
bool IsTextActive(ImGuiID id, ImGuiWindow* child, bool wasEditing) noexcept
{
    const ImGuiID active = ImGui::GetActiveID();
    if (active == id)
    {
        return true;
    }
    return wasEditing && child != nullptr && active != 0 && active == ImGui::GetWindowScrollbarID(child, ImGuiAxis_Y);
}

EditResult EditText(const char* id, std::string& value, const char* hint, int lines, bool isMixed)
{
    ImGui::PushID(id);
    const ImGuiID inputId = ImGui::GetID("##Value");
    EditTracker tracker(inputId);
    const bool isMultiline = lines > 0;
    const bool isHidden = isMixed && ImGui::GetActiveID() != inputId;
    if (isHidden)
    {
        // The value stays in the input, so that the edit starts from it: only its text is hidden.
        ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.0f, 0.0f, 0.0f, 0.0f));
    }

    bool isChanged = false;
    ImGuiWindow* child = nullptr;
    if (isMultiline)
    {
        ImGuiWindow* const window = ImGui::GetCurrentWindow();
        const int children = window->DC.ChildWindows.Size;
        const float height =
            static_cast<float>(lines) * ImGui::GetTextLineHeight() + ImGui::GetStyle().FramePadding.y * 2.0f;
        isChanged = InputStringMultiline("##Value", value, ImVec2(ImGui::CalcItemWidth(), height));
        child = window->DC.ChildWindows.Size > children ? window->DC.ChildWindows.back() : nullptr;
    }
    else
    {
        isChanged = InputString("##Value", isMixed ? nullptr : hint, value);
    }
    if (isHidden)
    {
        ImGui::PopStyleColor();
    }

    // All the text may be typed again to give it to all the objects.
    const ImGuiInputTextState* const state = ImGui::GetInputTextState(inputId);
    isChanged |= isMixed && state != nullptr && ImGui::GetActiveID() == inputId && state->EditedThisFrame;

    if (isHidden && ImGui::GetActiveID() != inputId && ImGui::IsItemVisible())
    {
        // A text of several lines is in a window of its own, drawn over this one.
        ImDrawList& drawList = child != nullptr ? *child->DrawList : *ImGui::GetWindowDrawList();
        const ImVec2 min = ImGui::GetItemRectMin();
        const float height = ImGui::GetFrameHeight();
        DrawFieldText(drawList, min, ImVec2(ImGui::GetItemRectMax().x, min.y + height), kMixedText);
    }
    ImGui::PopID();

    const bool isEditing = IsTextActive(inputId, child, tracker.WasEditing());
    if (!isEditing)
    {
        DiscardDeactivatedText(inputId);
    }
    return tracker.Finish(isEditing, isChanged);
}

} // namespace

EditResult TextField(const char* id, std::string& value, const char* hint, bool isMixed)
{
    return EditText(id, value, hint, 0, isMixed);
}

EditResult TextAreaField(const char* id, std::string& value, int visibleLines, bool isMixed)
{
    return EditText(id, value, nullptr, std::max(visibleLines, 1), isMixed);
}

} // namespace reality::editorui
