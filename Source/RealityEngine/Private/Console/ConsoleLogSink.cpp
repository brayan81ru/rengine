#include <RealityEngine/Console/ConsoleLogSink.h>

#include <RealityCore/Assert/Assert.h>
#include <RealityCore/Log/LogRecord.h>
#include <RealityEngine/Console/ConsoleOutput.h>

#include <algorithm>
#include <string>
#include <utility>

namespace reality::engine
{

ConsoleLogSink::ConsoleLogSink(std::size_t maxPending)
    : m_maxPending(std::max<std::size_t>(maxPending, 1))
{
    REALITY_ASSERT(maxPending >= 1);
}

void ConsoleLogSink::Write(const core::LogRecord& record)
{
    std::string text;
    text.reserve(record.m_category.size() + 2 + record.m_message.size());
    text += record.m_category;
    text += ": ";
    text += record.m_message;

    const std::lock_guard lock(m_mutex);
    m_pending.push_back({record.m_level, std::move(text), record.m_time});
    if (m_pending.size() > m_maxPending)
    {
        m_pending.pop_front();
    }
}

void ConsoleLogSink::Drain(ConsoleOutput& output)
{
    {
        // Nothing to do in most frames, and even an empty deque may allocate.
        const std::lock_guard lock(m_mutex);
        if (m_pending.empty())
        {
            return;
        }
    }
    std::deque<ConsoleLine> lines;
    {
        const std::lock_guard lock(m_mutex);
        lines.swap(m_pending);
    }
    for (const ConsoleLine& line : lines)
    {
        output.Add(line.level, line.text, line.time);
    }
}

} // namespace reality::engine
