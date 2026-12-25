#include <RealityEditorUI/Bars/MainMenuBar.h>

#include <RealityEditorUI/Bars/BarMetrics.h>
#include <RealityEditorUI/Commands/CommandRegistry.h>
#include <RealityEditorUI/Commands/ShortcutText.h>
#include <RealityEditorUI/Icons/IconDrawing.h>
#include <RealityEditorUI/Theme/EditorTheme.h>
#include <RealityEditorUI/Theme/FontScope.h>
#include <RealityEditorUI/Theme/ScaleMetrics.h>
#include <RealityEditorUI/Widgets/MenuItem.h>

#include <imgui.h>

#include <algorithm>
#include <utility>

namespace reality::editorui
{

MainMenuBar::MainMenuBar(CommandRegistry& commands) noexcept
    : m_commands(commands)
{
}

MainMenuBar::Menu& MainMenuBar::GetMenu(std::string_view name)
{
    const auto found = std::ranges::find(m_menus, name, &Menu::name);
    if (found != m_menus.end())
    {
        return *found;
    }
    return m_menus.emplace_back(Menu{std::string(name), {}});
}

void MainMenuBar::AddMenu(std::string_view menu)
{
    static_cast<void>(GetMenu(menu));
}

void MainMenuBar::AddCommand(std::string_view menu, std::string_view command)
{
    GetMenu(menu).entries.push_back({std::string(command), {}});
}

void MainMenuBar::AddSeparator(std::string_view menu)
{
    GetMenu(menu).entries.push_back({});
}

void MainMenuBar::AddCustom(std::string_view menu, std::function<void()> draw)
{
    GetMenu(menu).entries.push_back({{}, std::move(draw)});
}

void MainMenuBar::SetBrand(std::function<void(float height)> draw)
{
    m_brand = std::move(draw);
}

float MainMenuBar::Draw()
{
    const EditorTheme& theme = EditorTheme::Get();
    const BarMetrics metrics = ScaleMetrics(BarMetrics{}, theme.GetScale());
    const ImVec2 padding = ImGui::GetStyle().FramePadding;
    const float fontSize = ImGui::GetFontSize();
    // The height of a menu bar is that of a field: the padding makes it the one of the previous editor.
    ImGui::PushStyleVar(ImGuiStyleVar_FramePadding,
                        ImVec2(padding.x, std::max((metrics.menuBarHeight - fontSize) * 0.5f, padding.y)));
    float height = 0.0f;
    if (ImGui::BeginMainMenuBar())
    {
        height = ImGui::GetWindowHeight();
        ImGui::SetCursorPosX(metrics.statusBarPaddingX * 2.0f);
        if (m_brand)
        {
            m_brand(metrics.brandHeight);
        }
        else
        {
            const ImVec2 position = ImGui::GetCursorScreenPos();
            const float side = metrics.brandHeight * 0.7f;
            DrawIcon(*ImGui::GetWindowDrawList(), Icon::Cube,
                     ImVec2(position.x, ImGui::GetWindowPos().y + (height - side) * 0.5f), side,
                     ImGui::GetColorU32(theme.GetPalette().accentHovered));
            ImGui::SetCursorPosX(ImGui::GetCursorPosX() + side + metrics.statusBarPaddingX);
            const FontScope font(FontRole::Title);
            ImGui::AlignTextToFramePadding();
            ImGui::TextUnformatted("Reality Engine");
        }
        ImGui::SameLine(0.0f, metrics.statusItemGap * 2.0f);
        for (const Menu& menu : m_menus)
        {
            if (menu.entries.empty())
            {
                continue;
            }
            if (ImGui::BeginMenu(menu.name.c_str()))
            {
                ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, padding);
                for (const Entry& entry : menu.entries)
                {
                    if (entry.draw)
                    {
                        entry.draw();
                    }
                    else if (entry.command.empty())
                    {
                        ImGui::Separator();
                    }
                    else if (const CommandDesc* command = m_commands.Find(entry.command))
                    {
                        const std::string shortcut = GetShortcutText(command->shortcut);
                        const bool isEnabled = m_commands.IsEnabled(command->id);
                        bool isChecked = command->isChecked && command->isChecked();
                        const bool isChosen =
                            command->isChecked
                                ? ToggleMenuItem(command->label.c_str(), isChecked, shortcut.c_str(), isEnabled)
                                : MenuItem(command->label.c_str(), command->icon, shortcut.c_str(), isEnabled);
                        if (isChosen)
                        {
                            m_commands.Execute(command->id);
                        }
                    }
                }
                ImGui::PopStyleVar();
                ImGui::EndMenu();
            }
        }
        ImGui::EndMainMenuBar();
    }
    ImGui::PopStyleVar();
    return height;
}

} // namespace reality::editorui
