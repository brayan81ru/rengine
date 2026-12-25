#pragma once

#include <RealityCore/Platform/ProcessResult.h>
#include <RealityCore/Platform/ProcessRunOptions.h>

#include <chrono>
#include <filesystem>
#include <span>
#include <string>

namespace reality::core
{

// Runs other programs. One implementation per OS in Private/Platform/<OS>. For development tools: the game
// itself does not start processes.
//
// Threads: safe from any thread, several at once. A process must inherit only its own pipes: if it also got
// those of another one started at the same time, that one would seem to never end.
class PlatformProcess
{
public:
    // Runs the program and blocks until it ends or the timeout expires. There is no shell: each argument
    // arrives as it is, also with spaces, quotes or '\\' at the end. It gets the environment and the working
    // directory of this process, an empty standard input, and no console window.
    //
    // executable: a file, not searched for in PATH.
    // arguments: UTF-8, without the name of the program.
    // timeout: positive (asserted). Only the process itself is terminated, not those it started.
    //
    // Does not log.
    [[nodiscard]] static ProcessResult Run(const std::filesystem::path& executable,
                                           std::span<const std::string> arguments,
                                           std::chrono::milliseconds timeout);

    // The same for a long process that a person follows and may stop: see ProcessRunOptions.
    [[nodiscard]] static ProcessResult Run(const std::filesystem::path& executable,
                                           std::span<const std::string> arguments, const ProcessRunOptions& options);

    // Starts the program and returns at once: it goes on by itself when this process ends. It inherits no handles of this
    // one but the console. Same arguments as Run. Empty, or why it could not be started. Does not log.
    [[nodiscard]] static std::string StartDetached(const std::filesystem::path& executable,
                                                   std::span<const std::string> arguments);
};

} // namespace reality::core
