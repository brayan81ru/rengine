#pragma once

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace reality::core
{
class CVarRegistry;
}

namespace reality::engine
{
class Console;
struct ConsoleLine;
}

namespace reality::editor
{

class ConsoleInput;

// The docked console: what engine::Console says, filtered by level and text, and its command line. Commands, history and
// completion are those of engine::Console; this only draws them.
//
// Lifetime: the CVarRegistry must outlive it. Threads: the Game Thread.
class ConsolePanel
{
public:
    explicit ConsolePanel(core::CVarRegistry& cvars);
    ~ConsolePanel();

    ConsolePanel(const ConsolePanel&) = delete;
    ConsolePanel& operator=(const ConsolePanel&) = delete;

    // Once per frame, also while it is not seen.
    void Update();

    // The content of its window.
    void Draw();

    // Gives the keyboard to the command line at the next Draw.
    void FocusInput() noexcept;

private:
    void DrawFilters();
    void DrawLines();
    bool Accepts(const engine::ConsoleLine& line) const noexcept;

    std::unique_ptr<engine::Console> m_console;
    std::unique_ptr<ConsoleInput> m_input; // It uses the console.
    std::vector<const engine::ConsoleLine*> m_visible; // Of this frame; kept for its capacity.
    std::string m_filter;
    std::uint64_t m_seenCount = 0;
    bool m_isInfoShown = true;
    bool m_isWarningShown = true;
    bool m_isErrorShown = true;
    bool m_isTraceShown = false; // With Debug.
    bool m_isAutoScroll = true;
};

} // namespace reality::editor
