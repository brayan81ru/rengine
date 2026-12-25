#include <RealityEditor/Application/LevelToolbar.h>

#include <RealityEditorUI/Commands/CommandRegistry.h>
#include <RealityEditorUI/Icons/IconDrawing.h>
#include <RealityEditorUI/Theme/EditorTheme.h>
#include <RealityEditorUI/Widgets/ToolbarItems.h>

#include <algorithm>

namespace reality::editor
{
namespace
{

// A button of the previous editor: tint is the color of its icon while it can be used. Those of the transport have a
// backdrop; the others only under the mouse.
void CommandButton(editorui::CommandRegistry& commands, const char* id, editorui::Icon icon, const char* tooltip,
                   const ImVec4& tint, float width, bool hasBackdrop)
{
    const editorui::EditorPalette& palette = editorui::EditorTheme::Get().GetPalette();
    const float size = ImGui::GetFrameHeight();
    const bool isEnabled = commands.Find(id) != nullptr && commands.IsEnabled(id);
    ImGui::PushID(id);
    ImGui::BeginDisabled(!isEnabled);
    const ImVec2 min = ImGui::GetCursorScreenPos();
    const bool isPressed = ImGui::InvisibleButton("##Button", ImVec2(size * width, size));
    const ImVec2 max = ImGui::GetItemRectMax();
    ImDrawList& drawList = *ImGui::GetWindowDrawList();
    const bool isHovered = ImGui::IsItemHovered();
    if (hasBackdrop || isHovered)
    {
        drawList.AddRectFilled(min, max, ImGui::GetColorU32(isHovered ? ImGuiCol_ButtonHovered : ImGuiCol_Button),
                               ImGui::GetStyle().FrameRounding);
    }
    const float side = size * 0.72f;
    editorui::DrawIcon(drawList, icon, ImVec2((min.x + max.x - side) * 0.5f, (min.y + max.y - side) * 0.5f), side,
                       ImGui::GetColorU32(isEnabled ? tint : palette.textMuted));
    ImGui::SetItemTooltip("%s", tooltip);
    ImGui::EndDisabled();
    ImGui::PopID();
    if (isPressed)
    {
        commands.Execute(id);
    }
}

} // namespace

float LevelToolbar::Draw(editorui::CommandRegistry& commands, const ImVec2& position, float width)
{
    const editorui::EditorTheme& theme = editorui::EditorTheme::Get();
    const editorui::EditorPalette& palette = theme.GetPalette();
    const float height = theme.GetMetrics().toolbarHeight;
    const float padding = theme.GetMetrics().panelPaddingX;
    ImGui::SetNextWindowPos(position);
    ImGui::SetNextWindowSize(ImVec2(width, height));
    ImGui::PushStyleColor(ImGuiCol_WindowBg, palette.toolbarBg);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding,
                        ImVec2(padding, std::max((height - ImGui::GetFrameHeight()) * 0.5f, 0.0f)));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowMinSize, ImVec2(1.0f, 1.0f));
    ImGui::Begin("###LevelToolbar", nullptr,
                 ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings
                     | ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoDocking
                     | ImGuiWindowFlags_NoBringToFrontOnFocus);
    CommandButton(commands, "scene.save", editorui::Icon::Save, "Save scene (Ctrl+S)", palette.iconTint, 1.0f, false);
    ImGui::SameLine();
    editorui::ToolbarSeparator();
    CommandButton(commands, "playback.play", editorui::Icon::Play, "Play (F5)", palette.success, 1.25f, true);
    ImGui::SameLine(0.0f, 2.0f);
    CommandButton(commands, "playback.pause", editorui::Icon::Pause, "Pause simulation", palette.iconTint, 1.25f, true);
    ImGui::SameLine(0.0f, 2.0f);
    CommandButton(commands, "playback.stop", editorui::Icon::Stop, "Stop and return to editing", palette.error, 1.25f, true);
    ImGui::SameLine();
    ImGui::SetCursorPosX(std::max(ImGui::GetCursorPosX(), width - padding - ImGui::GetFrameHeight()));
    CommandButton(commands, "edit.preferences", editorui::Icon::Sliders, "Editor preferences", palette.iconTint, 1.0f, false);
    ImGui::GetWindowDrawList()->AddLine(ImVec2(position.x, position.y + height - 1.0f),
                                        ImVec2(position.x + width, position.y + height - 1.0f),
                                        ImGui::GetColorU32(palette.border));
    ImGui::End();
    ImGui::PopStyleVar(2);
    ImGui::PopStyleColor();
    return height;
}

} // namespace reality::editor
