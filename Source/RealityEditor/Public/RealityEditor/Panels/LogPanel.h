#pragma once

#include <cstdint>
#include <memory>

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

// What the log says since it was created, read only, with engine::Console. The command line, the filters and the
// completion are of Ticket E.6.
//
// Lifetime: the CVarRegistry must outlive it. Threads: the Game Thread.
class LogPanel
{
public:
    explicit LogPanel(core::CVarRegistry& cvars);
    ~LogPanel();

    LogPanel(const LogPanel&) = delete;
    LogPanel& operator=(const LogPanel&) = delete;

    // Once per frame, also while it is not seen.
    void Update();

    // The content of its window.
    void Draw();

private:
    std::unique_ptr<engine::Console> m_console;
    std::uint64_t m_seenCount = 0;
};

} // namespace reality::editor
