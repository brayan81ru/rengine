#include <RealityCore/Log/ConsoleLogSink.h>

#include <RealityCore/Log/Log.h>
#include <RealityCore/Log/LogFormatter.h>
#include <RealityCore/Platform/PlatformConsole.h>

namespace reality::core
{

ConsoleLogSink::ConsoleLogSink()
{
    m_line.reserve(kLogStackBufferSize);
}

void ConsoleLogSink::Write(const LogRecord& record)
{
    m_line.clear();
    LogFormatter::AppendLine(record, m_line);
    PlatformConsole::WriteError(m_line);
}

void ConsoleLogSink::Flush()
{
    PlatformConsole::FlushError();
}

} // namespace reality::core
