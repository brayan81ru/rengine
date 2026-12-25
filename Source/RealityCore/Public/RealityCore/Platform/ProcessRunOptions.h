#pragma once

#include <atomic>
#include <chrono>
#include <functional>
#include <string_view>

namespace reality::core
{

// How PlatformProcess::Run waits for a long process that a person can follow and stop.
struct ProcessRunOptions
{
    std::chrono::milliseconds m_timeout{}; // Positive (asserted).

    // Set by any thread: the process is terminated within 100 ms and the result is ProcessStatus::Cancelled. If it is already
    // set, the process does not start. Must outlive the call. nullptr: it cannot be stopped.
    const std::atomic<bool>* m_isCancelled = nullptr;

    // Each whole line of the output as it arrives, without its line ending; the last one also if it has none. Only during
    // Run, in the thread that calls it. The view is valid during the call. It must not throw. The result has the whole output
    // all the same.
    std::function<void(std::string_view line)> m_onLine{};
};

} // namespace reality::core
