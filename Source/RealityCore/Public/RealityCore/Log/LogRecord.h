#pragma once

#include <RealityCore/Diagnostics/SourceLocation.h>
#include <RealityCore/Log/LogLevel.h>

#include <chrono>
#include <cstdint>
#include <string_view>

namespace reality::core
{

// One message as delivered to the sinks. The views are only valid during ILogSink::Write.
struct LogRecord
{
    LogLevel m_level = LogLevel::Info;
    std::string_view m_category{};
    std::string_view m_message{}; // UTF-8, without trailing newline.
    SourceLocation m_location{};
    std::chrono::system_clock::time_point m_time{};
    std::uint32_t m_threadIndex = 0; // Small sequential id, assigned on a thread's first record.
};

} // namespace reality::core
