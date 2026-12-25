#pragma once

#include <RealityEngine/Console/ConsoleCommands.h>
#include <RealityEngine/Console/ConsoleHistory.h>
#include <RealityEngine/Console/ConsoleOutput.h>

#include <cstddef>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

namespace reality::engine
{

class ConsoleLogSink;

// The console of a running game: what it answers, what the log says, the history and the completion of names. It has no
// screen nor keyboard: ConsoleView draws it and edits the line, and tests use it alone.
//
// CVars, read once, by the constructor. StartupOnly:
// - sys.Console.MaxLines, sys.Console.MaxHistory: default to 1000 and 100, at least 1.
//
// Ownership: the application. While it exists, it has a sink in core::Logger.
// Lifetime: the CVarRegistry must outlive it.
// Threads: the Game Thread.
class Console
{
public:
    explicit Console(core::CVarRegistry& cvars);
    ~Console();

    Console(const Console&) = delete;
    Console& operator=(const Console&) = delete;

    // Takes what the log has said. Once per frame, also while it is not seen; ConsoleView::Draw calls it.
    void Update();

    // Runs a line as if it had been written: it is shown and goes to the history.
    void Execute(std::string_view line);

    // Completes the name that ends the text before the cursor, and returns what replaces all of that text: up to what
    // all the candidates share, and in the next calls, if the text is still the one that was returned, one candidate
    // after another. If there is more than one, the first call lists them in the output. Without candidates, the same
    // text. Valid until the next call.
    std::string_view Complete(std::string_view textBeforeCursor);

    // Empties the output, as "clear" does, without going to the history.
    void ClearOutput() noexcept { m_output.Clear(); }

    // To add those of the application.
    ConsoleCommands& GetCommands() noexcept { return m_commands; }

    ConsoleHistory& GetHistory() noexcept { return m_history; }
    const ConsoleOutput& GetOutput() const noexcept { return m_output; }

private:
    ConsoleOutput m_output;
    ConsoleCommands m_commands;
    ConsoleHistory m_history;
    std::shared_ptr<ConsoleLogSink> m_sink;

    std::vector<std::string> m_candidates; // While Complete goes through them.
    std::size_t m_candidate = 0;
    std::string m_completed; // The last result of Complete.
};

} // namespace reality::engine
