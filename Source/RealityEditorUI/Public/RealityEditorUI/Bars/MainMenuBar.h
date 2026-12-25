#pragma once

#include <functional>
#include <string>
#include <string_view>
#include <vector>

namespace reality::editorui
{

class CommandRegistry;

// The bar at the top: the brand, and menus whose entries are commands. It decides nothing: label, icon, shortcut, check
// mark and whether it can be chosen come from CommandRegistry.
//
//   menu.AddMenu("File");
//   menu.AddCommand("File", "scene.save");
//   menu.AddSeparator("File");
//
// A menu that has no entries is not drawn, so each one appears with the ticket that fills it.
//
// Ownership: the application. The registry must outlive it. Threads: the Game Thread.
class MainMenuBar
{
public:
    explicit MainMenuBar(CommandRegistry& commands) noexcept;

    MainMenuBar(const MainMenuBar&) = delete;
    MainMenuBar& operator=(const MainMenuBar&) = delete;

    // The menus are in the order of these calls. Nothing if it is already there.
    void AddMenu(std::string_view menu);

    // At the end of the menu, which is added if it is not there. A command that does not exist is not drawn.
    void AddCommand(std::string_view menu, std::string_view command);
    void AddSeparator(std::string_view menu);

    // Entries that are not a fixed list of commands, such as the panels: draw is called inside of the open menu.
    void AddCustom(std::string_view menu, std::function<void()> draw);

    // Replaces the name of the editor, at the left. draw: gets the height that it can use. Ticket E.5c gives the logo.
    void SetBrand(std::function<void(float height)> draw);

    // Once per frame of Dear ImGui, outside of any window. Returns its height.
    float Draw();

private:
    struct Entry
    {
        std::string command{}; // Empty: a separator, unless there is draw.
        std::function<void()> draw;
    };

    struct Menu
    {
        std::string name{};
        std::vector<Entry> entries{};
    };

    Menu& GetMenu(std::string_view name);

    CommandRegistry& m_commands;
    std::vector<Menu> m_menus;
    std::function<void(float)> m_brand;
};

} // namespace reality::editorui
