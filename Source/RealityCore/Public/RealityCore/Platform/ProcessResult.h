#pragma once

#include <RealityCore/Platform/ProcessStatus.h>

#include <string>

namespace reality::core
{

struct ProcessResult
{
    ProcessStatus status = ProcessStatus::NotStarted;
    int exitCode = -1; // Only with Exited.
    // Standard output and error together, in the order they arrived, as the process wrote them. With TimedOut
    // and Crashed, what it wrote until then. With NotStarted, the reason given by the OS.
    std::string output;
};

} // namespace reality::core
