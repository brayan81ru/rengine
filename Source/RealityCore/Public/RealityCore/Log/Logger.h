#pragma once

#include <RealityCore/Diagnostics/SourceLocation.h>
#include <RealityCore/Log/ILogSink.h>
#include <RealityCore/Log/LogCategory.h>

#include <memory>
#include <mutex>
#include <string_view>
#include <vector>

namespace reality::core
{

// Thread-safe dispatcher of log records to the registered sinks.
// Starts with one ConsoleLogSink. Records of level Error or higher flush every sink.
// Logging is synchronous: the calling thread takes a lock and runs every sink, including its I/O,
// before returning. Never log from the audio thread or from any other real-time thread.
class Logger
{
public:
    using SinkList = std::vector<std::shared_ptr<ILogSink>>;

    // Never destroyed, so logging from static destructors stays valid.
    static Logger& Get();

    Logger(const Logger&) = delete;
    Logger& operator=(const Logger&) = delete;

    void AddSink(std::shared_ptr<ILogSink> sink);

    // Once it returns, the sink receives no more calls.
    void RemoveSink(const ILogSink* sink);

    // Replaces every sink and returns the previous ones.
    SinkList SetSinks(SinkList sinks);

    // Stamps a record with time and thread, then dispatches it synchronously. Does not filter.
    // location and message are only read during the call. Not for the audio thread.
    void Submit(const LogCategory& category, LogLevel level, const SourceLocation& location,
                std::string_view message) noexcept;

    void Flush() noexcept;

private:
    Logger();

    void Dispatch(const LogRecord& record) noexcept;
    void FlushSinks() noexcept;

    std::mutex m_mutex;
    SinkList m_sinks;
};

} // namespace reality::core
