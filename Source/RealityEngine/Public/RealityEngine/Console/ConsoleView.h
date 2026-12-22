#pragma once

#include <string>

namespace reality::engine
{

class Console;

// The window of the console, with Dear ImGui: over the top of the screen, the last lines and below them the one that is
// being written. Warnings and errors have their own color, and long lines continue in the next one. Only the lines that
// are seen are laid out, unless they wrap.
//
//   imgui.BeginFrame(...);
//   consoleView.Draw();                    // Here, because commands must run before the systems.
//   CVarRegistry::Get().DispatchChanges(); // After it, so that the callbacks run in the same frame.
//
// Keys: the one above Tab opens and closes it, wherever the layout puts its character, which is not written: text is
// ignored while that key is down. Escape closes it. Enter runs the line and keeps the focus. Up and Down go through the
// history, and Tab completes, see Console. The rest are those of any text box of Dear ImGui, with selection, clipboard
// and repetition. When it opens it takes the focus, so the game receives no keyboard, see ImGuiSession; clicking
// outside gives it back without closing the console. Closing it leaves no window with the focus: by itself, Dear ImGui
// would give it to another one, such as StatsOverlay, and the game would still have no keyboard.
//
// New lines are followed while the end is visible; after scrolling up, the view stays where it is.
//
// CVars, read by every Draw:
// - sys.Console.Enabled: whether it can be opened. DevelopmentOnly. Defaults to true, and to false in Shipping, where
//   the project may enable it in its .ini, together with sys.ImGui.Enabled.
// - sys.Console.Height: part of the screen that it covers. Defaults to 0.5, limited to [0.1, 1].
// - sys.Console.Opacity: of the background. Defaults to 0.85, limited to [0, 1].
//
// Ownership: the application. Lifetime: the Console must outlive it.
// Threads: the Game Thread.
class ConsoleView
{
public:
    explicit ConsoleView(Console& console) noexcept
        : m_console(console)
    {
    }

    ConsoleView(const ConsoleView&) = delete;
    ConsoleView& operator=(const ConsoleView&) = delete;

    // Once per frame, also while it is closed, between ImGuiSession::BeginFrame and EndFrame.
    void Draw();

    bool IsOpen() const noexcept { return m_isOpen; }
    void SetOpen(bool isOpen) noexcept
    {
        m_isFocusPending = isOpen && (m_isFocusPending || !m_isOpen);
        m_isOpen = isOpen;
    }

private:
    Console& m_console;
    std::string m_line; // UTF-8. What is being written; kept while it is closed.
    bool m_isOpen = false;
    bool m_isFocusPending = false; // The next Draw gives the focus to the line.
};

} // namespace reality::engine
