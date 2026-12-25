#pragma once

#include <imgui.h>

#include <string>
#include <vector>

namespace reality::core
{
class CVarRegistry;
}

namespace reality::engine
{
class Console;
}

namespace reality::editor
{

// The command line of ConsolePanel, with the list of the names that start with what is written. Enter runs the line, Up
// and Down go through the history and Tab completes, all as engine::Console does them.
//
// Lifetime: the Console and the CVarRegistry must outlive it. Threads: the Game Thread.
class ConsoleInput
{
public:
    ConsoleInput(engine::Console& console, const core::CVarRegistry& cvars) noexcept
        : m_console(console)
        , m_cvars(cvars)
    {
    }

    // On the current window, with all its width.
    void Draw();

    void Focus() noexcept { m_focusFrames = kFocusFrames; }

private:
    // A panel that is just appearing cannot take the keyboard yet.
    static constexpr int kFocusFrames = 3;

    static int OnEvent(ImGuiInputTextCallbackData* data);
    void RefreshSuggestions();
    void DrawSuggestions(ImVec2 bottomLeft, float width);

    engine::Console& m_console;
    const core::CVarRegistry& m_cvars;
    std::string m_line;
    std::vector<std::string> m_suggestions;
    int m_focusFrames = 0;
    bool m_isReplaced = false; // By Tab or the history: the list stays.
    bool m_isCursorToEnd = false;
    bool m_isListHovered = false;
};

} // namespace reality::editor
