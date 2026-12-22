#pragma once

namespace reality::sandbox
{

// Exit code of the process.
enum class SandboxExitCode : int
{
    Success = 0,
    // Something that should work did not, validation errors included.
    Failure = 1,
    // The machine has no window system or usable GPU. CTest reports it as skipped.
    Unsupported = 77,
};

} // namespace reality::sandbox
