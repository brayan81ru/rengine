#pragma once

#include <cstddef>
#include <functional>
#include <string>
#include <string_view>

namespace reality::core
{

// Gives the whole lines of an output that grows, for ProcessRunOptions::m_onLine.
//
// Ownership: a PlatformProcess::Run, which outlives it with its function. Threads: one.
class ProcessLineFeed
{
public:
    explicit ProcessLineFeed(const std::function<void(std::string_view line)>& onLine);

    // output: the whole output so far, the same string that only grows.
    void Feed(const std::string& output);

    // After the last bytes: also the line without an ending.
    void Finish(const std::string& output);

private:
    void Give(std::string_view line) const;

    const std::function<void(std::string_view line)>& m_onLine;
    std::size_t m_start = 0; // Of the first line that has not been given.
};

} // namespace reality::core
