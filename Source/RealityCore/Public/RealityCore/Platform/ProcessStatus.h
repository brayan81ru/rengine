#pragma once

#include <cstdint>

namespace reality::core
{

// How a process run by PlatformProcess ended.
enum class ProcessStatus : std::uint8_t
{
    Exited, // By itself. The exit code tells whether it succeeded.
    NotStarted, // The file does not exist or cannot be executed, or the OS is out of resources.
    TimedOut, // It was terminated.
    Crashed // Ended by a signal. Windows has no such thing: there it is Exited with the code of the exception.
};

} // namespace reality::core
