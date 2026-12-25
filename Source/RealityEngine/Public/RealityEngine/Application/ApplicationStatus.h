#pragma once

namespace reality::engine
{

// How an application ended. The values are the exit codes of the process.
enum class ApplicationStatus : int
{
    Success = 0,
    Failure = 1, // Something that should work did not, with the reason logged.
    Unsupported = 77, // The machine has no window system or usable GPU. CTest reports it as skipped.
};

} // namespace reality::engine
