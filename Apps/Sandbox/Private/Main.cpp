// Sandbox: the incremental demo of Reality Engine. See docs/roadmap/MASTER_PLAN.md, section "Sandbox".
#include "SandboxApplication.h"
#include "SandboxLog.h"
#include "SandboxPaths.h"

#include <RealityCore/CVar/CVarRegistry.h>
#include <RealityCore/Config/ConfigSession.h>
#include <RealityCore/Config/ConfigSessionDesc.h>
#include <RealityCore/Log/Log.h>
#include <RealityCore/Platform/PlatformCommandLine.h>
#include <RealityRHI/Device/DeviceMessageCounters.h>

#include <cstdint>
#include <exception>
#include <utility>

namespace
{

reality::sandbox::SandboxExitCode RunSandbox()
{
    using namespace reality;
    using sandbox::LogSandbox;
    using sandbox::SandboxExitCode;

    const auto paths = sandbox::SandboxPaths::Find();
    if (!paths)
    {
        REALITY_LOG(LogSandbox, Error, "The folder of the executable is unknown");
        return SandboxExitCode::Failure;
    }

    core::ConfigSessionDesc config;
    config.m_projectFile = paths->GetProjectConfig();
    config.m_scalabilityFile = paths->GetScalabilityConfig();
    config.m_userFile = sandbox::SandboxPaths::GetUserConfig();
    if (auto arguments = core::PlatformCommandLine::GetArguments())
    {
        config.m_arguments = std::move(*arguments);
    }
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
