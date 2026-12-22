#include <RealityEditorUI/Widgets/HelpText.h>

#include <RealityEditorUI/Icons/IconDrawing.h>
#include <RealityEditorUI/Theme/EditorTheme.h>

#include <imgui.h>

namespace reality::editorui
{
namespace
{

constexpr float kTooltipWidthEm = 35.0f;

} // namespace

void MutedText(const char* text)
{
    ImGui::PushStyleColor(ImGuiCol_Text, EditorTheme::Get().GetPalette().textMuted);
    ImGui::TextUnformatted(text);
    ImGui::PopStyleColor();
}

void HelpMarker(const char* text)
{
    IconItem(Icon::Info, 0.0f, EditorTheme::Get().GetPalette().textMuted);
    if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled) && ImGui::BeginTooltip())
    {
        ImGui::PushTextWrapPos(ImGui::GetFontSize() * kTooltipWidthEm);
        ImGui::TextUnformatted(text);
        ImGui::PopTextWrapPos();
        ImGui::EndTooltip();
    }
}

} // namespace reality::editorui
