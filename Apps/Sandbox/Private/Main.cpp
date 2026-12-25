// Sandbox: the incremental demo of Reality Engine. See docs/roadmap/MASTER_PLAN.md, section "Sandbox".
#include "Reference/VillageExport.h"
#include "SandboxApplication.h"
#include "SandboxLog.h"
#include "SandboxPaths.h"

#include <RealityCore/CVar/CVarRegistry.h>
#include <RealityCore/Config/ConfigSession.h>
#include <RealityCore/Config/ConfigSessionDesc.h>
#include <RealityCore/Log/Log.h>
#include <RealityCore/Platform/Paths.h>
#include <RealityCore/Platform/PlatformCommandLine.h>
#include <RealityCore/Project/GameContentCommandLine.h>
#include <RealityCore/Project/GameContentLocator.h>
#include <RealityRHI/Device/DeviceMessageCounters.h>

#include <algorithm>
#include <cstdint>
#include <exception>
#include <optional>
#include <string>
#include <utility>

namespace
{

reality::sandbox::SandboxExitCode RunSandbox()
{
    using namespace reality;
    using sandbox::LogSandbox;
    using sandbox::SandboxExitCode;

    auto paths = sandbox::SandboxPaths::Find();
    if (!paths)
    {
        REALITY_LOG(LogSandbox, Error, "The folder of the executable is unknown");
        return SandboxExitCode::Failure;
    }

    core::ConfigSessionDesc config;
    config.m_userFile = sandbox::SandboxPaths::GetUserConfig();
    if (auto arguments = core::PlatformCommandLine::GetArguments())
    {
        config.m_arguments = std::move(*arguments);
    }
    core::GameContentRequest request;
    request.m_platform = REALITY_SANDBOX_PLATFORM;
    request.m_deployedDirectory = paths->GetGameDirectory();
    if (const std::string reason = core::GameContentCommandLine::Take(config.m_arguments, request); !reason.empty())
    {
        REALITY_LOG(LogSandbox, Error, "{}", reason);
        return SandboxExitCode::Failure;
    }
    std::string error;
    const std::optional<core::GameContent> content = core::GameContentLocator::Find(request, error);
    if (!content)
    {
        REALITY_LOG(LogSandbox, Error, "{}", error);
        return SandboxExitCode::Failure;
    }
    paths->SetAssetDirectory(content->m_cookedDirectory);
    // "--export-village <file>" writes Scenes/Village.rscene and quits. Before the configuration, so that no CVar of
    // the user changes what is written.
    if (const auto option = std::ranges::find(config.m_arguments, "--export-village"); option != config.m_arguments.end())
    {
        const auto file = option + 1 != config.m_arguments.end() ? core::Paths::FromUtf8(*(option + 1)) : std::nullopt;
        if (!file)
        {
            REALITY_LOG(LogSandbox, Error, "--export-village needs a file");
            return SandboxExitCode::Failure;
        }
        return sandbox::VillageExport::Write(content->m_cookedDirectory, *file) ? SandboxExitCode::Success
                                                                                : SandboxExitCode::Failure;
    }
    config.m_projectFile = content->m_configFile;
    config.m_scalabilityFile =
        content->m_scalabilityFile.empty() ? paths->GetScalabilityConfig() : content->m_scalabilityFile;
    const core::ConfigSession session(core::CVarRegistry::Get(), config);

    rhi::DeviceMessageCounters counters;
    SandboxExitCode result = SandboxExitCode::Success;
    {
        sandbox::SandboxApplication application(core::CVarRegistry::Get(), counters);
        result = application.Run(*paths);
    }
    // Read after the destruction of the device, which is validated too.
    const std::uint32_t errors = counters.errors.load();
    REALITY_LOG(LogSandbox, Info, "Validation errors: {}, warnings: {}", errors, counters.warnings.load());
    return errors == 0 ? result : SandboxExitCode::Failure;
}

} // namespace

int main()
{
    try
    {
        return static_cast<int>(RunSandbox());
    }
    catch (const std::exception& error)
    {
        REALITY_LOG(reality::sandbox::LogSandbox, Error, "Unexpected error: {}", error.what());
        return static_cast<int>(reality::sandbox::SandboxExitCode::Failure);
    }
}
