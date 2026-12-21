#pragma once

#include <RealityCore/Log/LogRecord.h>

#include <string>

namespace reality::core
{

// Text layout shared by the built-in sinks:
// "HH:MM:SS.mmm [Level] [Category] (T1) message", UTC time.
// Error and Fatal records also carry " (file:line)".
class LogFormatter
{
public:
    // Appends the line, ending in '\n'. Reusing out avoids allocations.
    static void AppendLine(const LogRecord& record, std::string& out);
};

} // namespace reality::core
