#pragma once

#include <RealityCore/Platform/ProcessResult.h>
#include <RealityCore/Platform/ProcessRunOptions.h>

#include <sys/types.h>

#include <chrono>
#include <filesystem>
#include <span>
#include <string>
#include <vector>

namespace reality::core
{

// The part of PlatformProcess that Linux and macOS share: what comes before and after posix_spawn. Creating
// the pipe and spawning differ, and are in each PlatformProcess.cpp.
class PosixChildProcess
{
public:
    // The argv of posix_spawn: the program, the arguments and a null. It points into both parameters, which
    // must outlive it. Empty if an argument has a NUL character.
    static std::vector<char*> MakeArgv(const std::filesystem::path& executable,
                                       std::span<const std::string> arguments);

    // Replaces the descriptor with a copy above the standard ones, closed on exec. It is needed if this
    // process has a standard descriptor closed, because a new one would take its number, and the redirections
    // of the child would overwrite it. false, with errno set, if it cannot.
    static bool MoveAboveStandard(int& descriptor) noexcept;

    // Reads output until the process ends, and reaps it. Kills it when the timeout expires or it is cancelled.
    // readEnd stays open: the caller closes it.
    static ProcessResult Collect(pid_t process, int readEnd, const ProcessRunOptions& options);

    static ProcessResult NotStarted(const std::string& what, int errorNumber);

    // PlatformProcess::StartDetached. environment: that of this process, which each system gives in its way.
    static std::string StartDetached(const std::filesystem::path& executable, std::span<const std::string> arguments,
                                     char** environment);
};

} // namespace reality::core
