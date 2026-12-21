#include <RealityCore/Log/Logger.h>

#include <RealityCore/Log/ConsoleLogSink.h>
#include <RealityCore/Log/LogFormatter.h>
#include <RealityCore/Platform/PlatformConsole.h>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdint>
#include <iterator>
#include <string>
#include <utility>

namespace reality::core
{
namespace
{

// True while this thread is inside a sink, to avoid locking the mutex twice.
thread_local bool t_dispatching = false;

std::uint32_t CurrentThreadIndex() noexcept
{
    static std::atomic<std::uint32_t> nextIndex{1};
    thread_local const std::uint32_t index = nextIndex.fetch_add(1, std::memory_order_relaxed);
    return index;
}

} // namespace

Logger& Logger::Get()
{
    static Logger* const instance = new Logger();
    return *instance;
}

Logger::Logger()
    : m_sinks{std::make_shared<ConsoleLogSink>()}
{
}

void Logger::AddSink(std::shared_ptr<ILogSink> sink)
{
    if (!sink)
    {
        return;
    }
    const std::scoped_lock lock(m_mutex);
    m_sinks.push_back(std::move(sink));
}

void Logger::RemoveSink(const ILogSink* sink)
{
    // Destroyed after unlocking: a sink destructor may log.
    SinkList removed;
    {
        const std::scoped_lock lock(m_mutex);
        const auto first = std::stable_partition(m_sinks.begin(), m_sinks.end(),
                                                 [sink](const auto& entry) { return entry.get() != sink; });
        removed.assign(std::make_move_iterator(first), std::make_move_iterator(m_sinks.end()));
        m_sinks.erase(first, m_sinks.end());
    }
}

Logger::SinkList Logger::SetSinks(SinkList sinks)
{
    std::erase(sinks, nullptr);
    const std::scoped_lock lock(m_mutex);
    m_sinks.swap(sinks);
    return sinks;
}

void Logger::Submit(const LogCategory& category, LogLevel level, const std::source_location& location,
                    std::string_view message) noexcept
{
    Dispatch(LogRecord{
        .m_level = level,
        .m_category = category.GetName(),
        .m_message = message,
        .m_location = location,
        .m_time = std::chrono::system_clock::now(),
        .m_threadIndex = CurrentThreadIndex(),
    });
}

void Logger::Flush() noexcept
{
    if (t_dispatching)
    {
        return;
    }
    const std::scoped_lock lock(m_mutex);
    t_dispatching = true;
    FlushSinks();
    t_dispatching = false;
}

void Logger::Dispatch(const LogRecord& record) noexcept
{
    if (t_dispatching)
    {
        // Logged from inside a sink: bypass the sinks instead of deadlocking.
        try
        {
            std::string line;
            LogFormatter::AppendLine(record, line);
            PlatformConsole::WriteError(line);
        }
        catch (...)
        {
            // Out of memory: the record is lost, logging must not throw.
        }
        return;
    }

    const std::scoped_lock lock(m_mutex);
    t_dispatching = true;
    for (const auto& sink : m_sinks)
    {
        try
        {
            sink->Write(record);
        }
        catch (...)
        {
            // A failing sink must not take the others, or the caller, down.
        }
    }
    if (record.m_level >= LogLevel::Error)
    {
        FlushSinks();
    }
    t_dispatching = false;
}

void Logger::FlushSinks() noexcept
{
    for (const auto& sink : m_sinks)
    {
        try
        {
            sink->Flush();
        }
        catch (...)
        {
            // Same policy as Write.
        }
    }
}

} // namespace reality::core
