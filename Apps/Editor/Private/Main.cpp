// The editor of Reality Engine. See docs/roadmap/MASTER_PLAN.md, phase E.
#include "EditorApplication.h"
#include "EditorLog.h"
#include "EditorPaths.h"

#include <RealityCore/CVar/CVarRegistry.h>
#include <RealityCore/Config/ConfigSession.h>
#include <RealityCore/Config/ConfigSessionDesc.h>
#include <RealityCore/Log/Log.h>
#include <RealityCore/Platform/PlatformCommandLine.h>
#include <RealityCore/Platform/PlatformPaths.h>
#include <RealityCore/Platform/PlatformProcess.h>
#include <RealityCore/Project/ProjectLayout.h>
#include <RealityEditor/Application/EditorCommandLine.h>
#include <RealityEditor/Project/EditorProject.h>
#include <RealityRHI/Device/DeviceMessageCounters.h>

#include <cstdint>
#include <exception>
#include <filesystem>
#include <memory>
#include <optional>
#include <string>
#include <system_error>
#include <vector>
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
    // Before the ConfigSession: the CVars that are only read at the start are those of the project.
    std::unique_ptr<editor::EditorProject> project;
    std::string projectError;
    if (!options.project.empty())
    {
        const bool isUnattended = !options.screenshot.empty() && options.import.empty() && options.saveScene.empty();
        if (auto layout = core::ProjectLayout::Find(options.project, options.library, projectError))
        {
            project = editor::EditorProject::Open(
                std::move(*layout), isUnattended ? editor::ProjectAccess::ReadOnly : editor::ProjectAccess::Edit,
                projectError);
        }
        if (!project)
        {
            REALITY_LOG(LogEditorApp, Error, "{}", projectError);
            if (!options.screenshot.empty())
            {
                return EditorExitCode::Failure;
            }
        }
    }
    if (project)
    {
        config.m_projectFile = project->GetLayout().GetConfigFile();
        std::error_code missing;
        if (std::filesystem::exists(project->GetLayout().GetScalabilityFile(), missing))
        {
            config.m_scalabilityFile = project->GetLayout().GetScalabilityFile();
        }
    }
    const core::ConfigSession session(core::CVarRegistry::Get(), config);

    rhi::DeviceMessageCounters counters;
    EditorExitCode result = EditorExitCode::Success;
    std::optional<std::vector<std::string>> launch;
    {
        editorapp::EditorApplication application(core::CVarRegistry::Get(), counters, std::move(options), project.get(),
                                                 std::move(projectError));
        result = application.Run(*paths);
        launch = application.GetLaunch();
    }
    project.reset(); // Its lock, before another editor may want it.
    // Choosing a project starts the editor again, as Unity does.
    if (launch)
    {
        const auto executable = core::PlatformPaths::ExecutablePath();
        const std::string reason = executable ? core::PlatformProcess::StartDetached(*executable, *launch)
                                              : std::string("the executable is unknown");
        if (!reason.empty())
        {
            REALITY_LOG(LogEditorApp, Error, "The editor cannot be started again: {}", reason);
            result = EditorExitCode::Failure;
        }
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
