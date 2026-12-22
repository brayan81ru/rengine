#include <RealityEditorUI/Widgets/MenuItem.h>

#include <RealityEditorUI/Icons/IconDrawing.h>

#include <imgui_internal.h>

#include <algorithm>
#include <cmath>
#include <cstddef>

namespace reality::editorui
{
namespace
{

// The column of the icons is made with spaces, which Dear ImGui measures and aligns as any other icon of a menu.
bool Entry(const char* label, Icon icon, const char* shortcut, bool isSelected, bool isEnabled)
{
    const float side = ImGui::GetFontSize();
    char blank[32];
    const float space = ImGui::CalcTextSize(" ").x;
    const std::size_t count =
        std::min(sizeof(blank) - 1, static_cast<std::size_t>(std::ceil(side / std::max(space, 1.0f))));
    std::fill_n(blank, count, ' ');
    blank[count] = '\0';

    ImGuiWindow* const window = ImGui::GetCurrentWindow();
    const ImVec2 position = ImGui::GetCursorScreenPos();
    const bool isVertical = window->DC.LayoutType == ImGuiLayoutType_Vertical;
    const bool isChosen = ImGui::MenuItemEx(label, blank, shortcut, isSelected, isEnabled);
    // A menu bar has no column of icons.
    if (isVertical && ImGui::IsItemVisible())
    {
        DrawIcon(*window->DrawList, icon,
                 ImVec2(position.x + static_cast<float>(window->DC.MenuColumns.OffsetIcon),
                        position.y + window->DC.PrevLineTextBaseOffset),
                 side, ImGui::GetColorU32(isEnabled ? ImGuiCol_Text : ImGuiCol_TextDisabled));
    }
    return isChosen;
}

} // namespace

bool MenuItem(const char* label, Icon icon, const char* shortcut, bool isEnabled)
{
    return Entry(label, icon, shortcut, false, isEnabled);
}

bool ToggleMenuItem(const char* label, bool& value, const char* shortcut, bool isEnabled)
{
    const bool isChosen = Entry(label, Icon::None, shortcut, value, isEnabled);
    if (isChosen)
    {
        value = !value;
    }
    return isChosen;
}

} // namespace reality::editorui
