// Player: the deployed game. See docs/architecture/projects.md.
#include "PlayerApplication.h"
#include "PlayerLog.h"
#include "PlayerPaths.h"

#include <RealityCore/CVar/CVar.h>
#include <RealityCore/CVar/CVarRegistry.h>
#include <RealityCore/Config/ConfigSession.h>
#include <RealityCore/Config/ConfigSessionDesc.h>
#include <RealityCore/Formats/PipelineSetFormat.h>
#include <RealityCore/Log/Log.h>
#include <RealityCore/Platform/Paths.h>
#include <RealityCore/Platform/PlatformCommandLine.h>
#include <RealityCore/Project/GameContentCommandLine.h>
#include <RealityCore/Project/GameContentLocator.h>
#include <RealityEngine/Application/ApplicationHost.h>
#include <RealityEngine/Application/GraphicsHost.h>
#include <RealityEngine/Application/ImageCapture.h>
#include <RealityEngine/Project/GameWindowSettings.h>
#include <RealityRHI/Device/DeviceMessageCounters.h>

#include <algorithm>
#include <cstdint>
#include <exception>
#include <optional>
#include <string>
#include <utility>

namespace reality::player
{

REALITY_DEFINE_LOG_CATEGORY(LogPlayer, "Player", Info);

} // namespace reality::player

namespace
{

reality::core::CVar<std::int32_t> CVarExitAfterFrames("sys.Player.ExitAfterFrames", 0,
                                                      "Quits after this many frames. 0: never.");
reality::core::CVar<bool> CVarRequireScene("sys.Player.RequireScene", false,
                                           "Fails if no frame showed the 3D scene, for unattended runs.");
reality::core::CVar<std::string> CVarCacheDirectory(
    "sys.Player.PipelineCacheDirectory", "",
    "Where the pipeline cache is kept, instead of the data folder of the user: for tests.",
    reality::core::CVarFlags::DevelopmentOnly);

reality::engine::ApplicationStatus RunPlayer()
{
    using namespace reality;
    using engine::ApplicationStatus;
    using player::LogPlayer;

    const auto paths = player::PlayerPaths::Find();
    if (!paths)
    {
        REALITY_LOG(LogPlayer, Error, "The folder of the executable is unknown");
        return ApplicationStatus::Failure;
    }

    core::ConfigSessionDesc config;
    if (auto arguments = core::PlatformCommandLine::GetArguments())
    {
        config.m_arguments = std::move(*arguments);
    }
    core::GameContentRequest request;
    request.m_platform = REALITY_PLAYER_PLATFORM;
    request.m_deployedDirectory = paths->GetGameDirectory();
#if !REALITY_SHIPPING
    // A deployed game only runs the one next to it.
    if (const std::string reason = core::GameContentCommandLine::Take(config.m_arguments, request); !reason.empty())
    {
        REALITY_LOG(LogPlayer, Error, "{}", reason);
        return ApplicationStatus::Failure;
    }
#endif
    std::string error;
    const std::optional<core::GameContent> content = core::GameContentLocator::Find(request, error);
    if (!content)
    {
        REALITY_LOG(LogPlayer, Error, "{}", error);
        return ApplicationStatus::Failure;
    }
    const std::string& name = content->m_descriptor.m_name;
    config.m_projectFile = content->m_configFile;
    config.m_scalabilityFile =
        content->m_scalabilityFile.empty() ? paths->GetScalabilityConfig() : content->m_scalabilityFile;
    config.m_userFile = player::PlayerPaths::GetUserConfig(name);
    const core::ConfigSession session(core::CVarRegistry::Get(), config);

    rhi::DeviceMessageCounters counters;
    ApplicationStatus result = ApplicationStatus::Success;
    {
        const engine::GameWindowSettings window = engine::GameWindowSettings::Read();
        engine::ApplicationHostDesc desc;
        desc.m_window.title = name;
        desc.m_window.size = window.m_size;
        desc.m_window.mode = window.m_mode;
        desc.m_window.resizable = window.m_isResizable;
        desc.m_window.visible = false; // Shown with its first frames.
        desc.m_shaderDirectory = paths->GetShaderDirectory();
        desc.m_pipelineCacheDirectory = player::PlayerPaths::GetPipelineCacheDirectory(name);
        if (const auto directory = core::Paths::FromUtf8(CVarCacheDirectory.Get()); directory && !directory->empty())
        {
            desc.m_pipelineCacheDirectory = *directory;
        }
        desc.m_pipelineListFile = content->m_cookedDirectory / core::PipelineSetFormat::kFileName;
        desc.m_hasImGui = false;
        desc.m_frameLimit = static_cast<std::uint64_t>(std::max(CVarExitAfterFrames.Get(), 0));
        const auto host = engine::ApplicationHost::Create(std::move(desc), counters, result);
        if (!host)
        {
            return result;
        }
        engine::ImageCapture capture(host->GetGraphics().GetDevice());
        host->AddCapture(capture);
        const auto application = player::PlayerApplication::Create(*host, core::CVarRegistry::Get(), *content);
        if (!application)
        {
            return ApplicationStatus::Failure;
        }
        result = host->Run(*application);
        if (application->HasFailed() || (CVarRequireScene.Get() && host->GetSceneFrames() == 0))
        {
            REALITY_LOG(LogPlayer, Error, "The scene was never shown");
            result = ApplicationStatus::Failure;
        }
    }
    // Read after the destruction of the device, which is validated too.
    const std::uint32_t errors = counters.errors.load();
    REALITY_LOG(LogPlayer, Info, "Validation errors: {}, warnings: {}", errors, counters.warnings.load());
    return errors == 0 ? result : ApplicationStatus::Failure;
}

} // namespace

int main()
{
    try
    {
        return static_cast<int>(RunPlayer());
    }
    catch (const std::exception& error)
    {
        REALITY_LOG(reality::player::LogPlayer, Error, "Unexpected error: {}", error.what());
        return static_cast<int>(reality::engine::ApplicationStatus::Failure);
    }
}
