#pragma once

#include <cstdint>

namespace reality::core
{

// Severity of a log record, ordered from the most to the least verbose.
// Off is only a threshold: no record is ever emitted with it.
enum class LogLevel : std::uint8_t
{
    Trace,
    Debug,
    Info,
    Warning,
    Error,
    Fatal,
    Off,
};

} // namespace reality::core
