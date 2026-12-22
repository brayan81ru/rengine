#include <RealityEditorUI/Widgets/CheckboxField.h>

#include <imgui.h>

namespace reality::editorui
{

EditResult CheckboxField(const char* id, bool& value, bool isMixed)
{
    ImGui::PushID(id);
    bool edited = !isMixed && value;
    const bool isClicked = ImGui::Checkbox("##Value", &edited);
    ImGui::PopID();
    if (isClicked)
    {
        value = edited;
        return {.started = true, .changed = true, .finished = true, .changedComponents = 1};
    }
    if (isMixed && ImGui::IsItemVisible())
    {
        const ImVec2 min = ImGui::GetItemRectMin();
        const float side = ImGui::GetItemRectSize().y;
        ImGui::GetWindowDrawList()->AddLine(ImVec2(min.x + side * 0.25f, min.y + side * 0.5f),
                                            ImVec2(min.x + side * 0.75f, min.y + side * 0.5f),
                                            ImGui::GetColorU32(ImGuiCol_Text), side * 0.1f);
    }
    return {};
}

} // namespace reality::editorui
