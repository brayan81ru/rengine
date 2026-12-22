#pragma once

#include <RealityCore/Log/LogLevel.h>

#include <string>

namespace reality::engine
{

// A line of the console. See ConsoleOutput.
struct ConsoleLine
{
    core::LogLevel level = core::LogLevel::Info; // For its color.
    std::string text; // UTF-8, without line breaks.
};

} // namespace reality::engine
