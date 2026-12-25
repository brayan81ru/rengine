// The editor of Reality Engine. See docs/roadmap/MASTER_PLAN.md, phase E.
#include "EditorApplication.h"
#include "EditorLog.h"
#include "EditorPaths.h"

#include <RealityCore/CVar/CVarRegistry.h>
#include <RealityCore/Config/ConfigSession.h>
#include <RealityCore/Config/ConfigSessionDesc.h>
#include <RealityCore/Log/Log.h>
#include <RealityCore/Platform/PlatformCommandLine.h>
#include <RealityEditor/Application/EditorCommandLine.h>
#include <RealityRHI/Device/DeviceMessageCounters.h>

#include <cstdint>
#include <exception>
#include <string>
#include <utility>

namespace reality::editorapp
{

REALITY_DEFINE_LOG_CATEGORY(LogEditorApp, "Editor", Info);

} // namespace reality::editorapp

namespace
{

reality::editorapp::EditorExitCode RunEditor()
{
    using namespace reality;
    using editorapp::EditorExitCode;
    using editorapp::LogEditorApp;

    const auto paths = editorapp::EditorPaths::Find();
    if (!paths)
    {
        REALITY_LOG(LogEditorApp, Error, "The folder of the executable is unknown");
        return EditorExitCode::Failure;
    }

    core::ConfigSessionDesc config;
    config.m_projectFile = paths->GetProjectConfig();
    config.m_scalabilityFile = paths->GetScalabilityConfig();
    config.m_userFile = editorapp::EditorPaths::GetUserConfig();
    if (auto arguments = core::PlatformCommandLine::GetArguments())
    {
        config.m_arguments = std::move(*arguments);
    }
    editor::EditorOptions options;
    if (const std::string reason = editor::EditorCommandLine::Parse(config.m_arguments, options); !reason.empty())
    {
        REALITY_LOG(LogEditorApp, Error, "{}", reason);
        return EditorExitCode::InvalidArguments;
    }
    const core::ConfigSession session(core::CVarRegistry::Get(), config);

    rhi::DeviceMessageCounters counters;
    EditorExitCode result = EditorExitCode::Success;
    {
        editorapp::EditorApplication application(core::CVarRegistry::Get(), counters, std::move(options));
        result = application.Run(*paths);
    }
    // Read after the destruction of the device, which is validated too.
    const std::uint32_t errors = counters.errors.load();
    REALITY_LOG(LogEditorApp, Info, "Validation errors: {}, warnings: {}", errors, counters.warnings.load());
    return errors == 0 ? result : EditorExitCode::Failure;
}

} // namespace

int main()
{
    try
    {
        return static_cast<int>(RunEditor());
    }
    catch (const std::exception& error)
    {
        REALITY_LOG(reality::editorapp::LogEditorApp, Error, "Unexpected error: {}", error.what());
        return static_cast<int>(reality::editorapp::EditorExitCode::Failure);
    }
}
