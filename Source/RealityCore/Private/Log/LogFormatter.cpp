#include <RealityCore/Log/LogFormatter.h>

#include <chrono>
#include <format>
#include <iterator>
#include <string_view>

namespace reality::core
{
namespace
{

std::string_view LevelName(LogLevel level) noexcept
{
    switch (level)
    {
    case LogLevel::Trace: return "Trace";
    case LogLevel::Debug: return "Debug";
    case LogLevel::Info: return "Info";
    case LogLevel::Warning: return "Warning";
    case LogLevel::Error: return "Error";
    case LogLevel::Fatal: return "Fatal";
    case LogLevel::Off: break;
    }
    return "Off";
}

} // namespace

void LogFormatter::AppendLine(const LogRecord& record, std::string& out)
{
    const auto sinceMidnight = record.m_time - std::chrono::floor<std::chrono::days>(record.m_time);
    const std::chrono::hh_mm_ss time(std::chrono::floor<std::chrono::milliseconds>(sinceMidnight));

    std::format_to(std::back_inserter(out), "{:02}:{:02}:{:02}.{:03} [{}] [{}] (T{}) {}",
                   time.hours().count(), time.minutes().count(), time.seconds().count(),
                   time.subseconds().count(), LevelName(record.m_level), record.m_category,
                   record.m_threadIndex, record.m_message);
    if (record.m_level >= LogLevel::Error)
    {
        std::format_to(std::back_inserter(out), " ({}:{})", record.m_location.m_file,
                       record.m_location.m_line);
    }
    out.push_back('\n');
}

} // namespace reality::core
