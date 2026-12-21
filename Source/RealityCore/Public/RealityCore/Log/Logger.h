#pragma once

#include <RealityCore/Log/ILogSink.h>
#include <RealityCore/Log/LogCategory.h>

#include <memory>
#include <mutex>
#include <source_location>
#include <string_view>
#include <vector>

namespace reality::core
{

// Thread-safe dispatcher of log records to the registered sinks.
// Starts with one ConsoleLogSink. Records of level Error or higher flush every sink.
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

    // Stamps a record with time and thread, then dispatches it. Does not filter.
    void Submit(const LogCategory& category, LogLevel level, const std::source_location& location,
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
