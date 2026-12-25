#include <Shader/ShaderToolRunner.h>

#include <RealityCore/Platform/Paths.h>
#include <RealityCore/Platform/PlatformProcess.h>

#include <mutex>
#include <optional>
#include <system_error>

namespace reality::cooker
{

bool ShaderToolRunner::Run(const std::filesystem::path& tool, std::span<const std::string> arguments,
                           std::chrono::milliseconds timeout, std::string& error)
{
    const core::ProcessResult result = core::PlatformProcess::Run(tool, arguments, timeout);
    const std::string name = core::Paths::ToUtf8(tool).value_or("a tool");
    switch (result.status)
    {
    case core::ProcessStatus::NotStarted:
        error = "cannot run " + name + ": " + result.output;
        return false;
    case core::ProcessStatus::TimedOut:
        error = name + " did not finish in " + std::to_string(timeout.count()) + " ms\n" + result.output;
        return false;
    case core::ProcessStatus::Crashed:
        error = name + " crashed\n" + result.output;
        return false;
    case core::ProcessStatus::Cancelled: // Never: it is run without ProcessRunOptions.
    case core::ProcessStatus::Exited:
        break;
    }
    if (result.exitCode != 0)
    {
        error = name + " failed with the code " + std::to_string(result.exitCode) + "\n" + result.output;
        return false;
    }
    return true;
}

bool ShaderToolRunner::RunOnFile(const std::filesystem::path& tool, std::vector<std::string> arguments,
                                 const std::filesystem::path& file, std::chrono::milliseconds timeout,
                                 std::string& error)
{
    // The working directory is of the whole process: one at a time.
    static std::mutex workingDirectory;
    const std::scoped_lock lock(workingDirectory);
    const std::optional<std::string> name = core::Paths::ToUtf8(file.filename());
    std::error_code code;
    const std::filesystem::path previous = std::filesystem::current_path(code);
    if (!code && name)
    {
        std::filesystem::current_path(file.parent_path().empty() ? previous : file.parent_path(), code);
    }
    if (code || !name)
    {
        error = "cannot enter the folder of " + core::Paths::ToUtf8(file).value_or("an input");
        return false;
    }
    arguments.push_back(*name);
    const bool succeeded = Run(tool, arguments, timeout, error);
    std::filesystem::current_path(previous, code);
    return succeeded;
}

} // namespace reality::cooker
