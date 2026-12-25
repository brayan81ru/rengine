#pragma once

#include <RealityCore/Log/LogLevel.h>
#include <RealityEngine/Console/ConsoleLine.h>

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <deque>
#include <string_view>

namespace reality::engine
{

// The last lines of the console: what the commands answer, and the log.
//
// Ownership: Console. Commands receive a reference that is valid during the call.
// Threads: the Game Thread.
class ConsoleOutput
{
public:
    // maxLines: the oldest ones are dropped. At least 1 (asserted).
    explicit ConsoleOutput(std::size_t maxLines);

    // One line for each one of text, which may have several. What is not valid UTF-8 is replaced by U+FFFD.
    void Add(core::LogLevel level, std::string_view text,
             std::chrono::system_clock::time_point time = std::chrono::system_clock::now());

    void Clear() noexcept { m_lines.clear(); }

    // Oldest first. Valid until the next call that changes it.
    const std::deque<ConsoleLine>& GetLines() const noexcept { return m_lines; }

    // Lines added since the start, dropped ones included, so that a view that is scrolled up stays where it is.
    std::uint64_t GetAddedCount() const noexcept { return m_addedCount; }

private:
    std::deque<ConsoleLine> m_lines;
    std::size_t m_maxLines;
    std::uint64_t m_addedCount = 0;
};

} // namespace reality::engine
