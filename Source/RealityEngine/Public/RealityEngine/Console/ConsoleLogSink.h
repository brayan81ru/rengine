#pragma once

#include <RealityCore/Log/ILogSink.h>
#include <RealityEngine/Console/ConsoleLine.h>

#include <cstddef>
#include <deque>
#include <mutex>

namespace reality::engine
{

class ConsoleOutput;

// Takes the log to the console on the screen. Not core::ConsoleLogSink, which writes to the one of the system.
//
// Ownership: shared with the Logger. Console adds it and removes it.
// Threads: Write is called by any thread that logs, and only copies the message. Drain, by the Game Thread.
class ConsoleLogSink final : public core::ILogSink
{
public:
    // maxPending: messages kept between two Drain; the oldest ones are dropped. At least 1 (asserted).
    explicit ConsoleLogSink(std::size_t maxPending);

    // As "Category: message".
    void Write(const core::LogRecord& record) override;
    void Flush() override {}

    // Moves what has arrived to output, in order.
    void Drain(ConsoleOutput& output);

private:
    std::mutex m_mutex; // Of m_pending. Never held while output is used, which could log.
    std::deque<ConsoleLine> m_pending;
    std::size_t m_maxPending;
};

} // namespace reality::engine
