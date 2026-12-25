// EditorApplication without a project: the Project Hub, and how another process is asked for.
#include "EditorApplication.h"

#include "BrandingAssets.h"
#include "EditorLog.h"
#include "EditorPaths.h"

#include <RealityCore/Log/Log.h>
#include <RealityCore/Platform/FileSystem.h>
#include <RealityCore/Platform/Paths.h>
#include <RealityCore/Platform/PlatformFileDialog.h>
#include <RealityCore/Project/ProjectLayout.h>
#include <RealityEditor/Application/EditorShell.h>
#include <RealityEditor/Documents/SceneDocumentCommands.h>
#include <RealityEditor/Project/ProjectHub.h>
#include <RealityEditor/Project/ProjectHubDesc.h>
#include <RealityEditor/Project/ProjectTemplates.h>
#include <RealityEngine/ImGui/ImGuiSession.h>
#include <RealityRHI/Platform/Window.h>

#include <imgui.h>

#include <chrono>
#include <utility>

namespace reality::editorapp
{
namespace
{

editor::RecentProjects ReadRecent(const std::filesystem::path& file)
{
    const auto text = core::FileSystem::ReadText(file);
    return text ? editor::RecentProjects::Read(*text) : editor::RecentProjects{};
}

void WriteRecent(const editor::RecentProjects& recent)
{
    const std::filesystem::path file = EditorPaths::GetRecentProjectsFile();
    if (!file.empty()
        && (!core::FileSystem::CreateDirectories(file.parent_path())
            || !core::FileSystem::WriteText(file, recent.Write())))
    {
        REALITY_LOG(LogEditorApp, Warning, "The list of recent projects cannot be saved");
    }
}

// The arguments that start the editor on a project.
std::vector<std::string> ProjectArguments(const std::filesystem::path& root, const std::filesystem::path& library)
{
    std::vector<std::string> arguments{"--project", core::Paths::ToUtf8(root).value_or(std::string())};
    if (!library.empty())
    {
        arguments.insert(arguments.end(), {"--library", core::Paths::ToUtf8(library).value_or(std::string())});
    }
    return arguments;
}

} // namespace

void EditorApplication::CreateHub(const EditorPaths& paths)
{
    editor::ProjectHubDesc desc;
    desc.m_recent = ReadRecent(EditorPaths::GetRecentProjectsFile());
    const editor::RecentProjects samples = ReadRecent(paths.GetSamplesFile());
    desc.m_samples.assign(samples.GetProjects().begin(), samples.GetProjects().end());
    desc.m_templates = editor::ProjectTemplates::Find(paths.GetTemplatesDirectory());
    // Beside the last project; the first time, in the data folder of the user.
    const auto recent = desc.m_recent.GetProjects();
    desc.m_newProjectParent =
        recent.empty() ? EditorPaths::GetDefaultProjectsDirectory() : recent.front().m_root.parent_path();
    if (recent.empty() && m_options.screenshot.empty() && !desc.m_newProjectParent.empty())
    {
        static_cast<void>(core::FileSystem::CreateDirectories(desc.m_newProjectParent));
    }
    desc.m_engineVersion = REALITY_EDITOR_VERSION;
    if (m_branding)
    {
        desc.m_logo = m_branding->GetLogoHorizontal().id;
        desc.m_logoAspect = m_branding->GetLogoHorizontal().aspect;
    }
    desc.m_error = m_hubError;
    desc.m_isCreating = m_options.isNewProject;
    m_recentCount = recent.size();
    m_hub = std::make_unique<editor::ProjectHub>(std::move(desc), m_shell->GetDialogs());
}

void EditorApplication::UpdateHub()
{
    const std::optional<editor::RecentProject> chosen = m_hub->Draw();
    m_shell->GetDialogs().Draw();
    if (m_options.screenshot.empty() && m_hub->GetRecent().GetProjects().size() != m_recentCount)
    {
        m_recentCount = m_hub->GetRecent().GetProjects().size();
        WriteRecent(m_hub->GetRecent());
    }
    if (chosen)
    {
        m_launch = ProjectArguments(chosen->m_root, chosen->m_library);
    }
    if (chosen || m_hub->IsQuitRequested())
    {
        m_shell->RequestQuit();
    }
}

void EditorApplication::RememberProject()
{
    if (m_project->IsReadOnly() || !m_options.screenshot.empty())
    {
        return;
    }
    editor::RecentProjects recent = ReadRecent(EditorPaths::GetRecentProjectsFile());
    editor::RecentProject project;
    project.m_root = m_project->GetLayout().GetRoot();
    if (!m_options.library.empty())
    {
        project.m_library = m_project->GetLayout().GetLibraryDirectory();
    }
    project.m_name = m_project->GetDescriptor().m_name;
    project.m_openedAt = std::chrono::duration_cast<std::chrono::seconds>(
                             std::chrono::system_clock::now().time_since_epoch())
                             .count();
    recent.Add(std::move(project));
    WriteRecent(recent);
}

void EditorApplication::AddProjectCommands()
{
    editorui::CommandRegistry& commands = m_shell->GetCommands();
    commands.Add({.id = "project.new",
                  .label = "New Project...",
                  .icon = editorui::Icon::Project,
                  .execute = [this] { LeaveFor({"--new-project"}); }});
    commands.Add({.id = "project.open",
                  .label = "Open Project...",
                  .icon = editorui::Icon::Folder,
                  .execute = [this] { m_pendingDialog = [this] { OpenOtherProject(); }; }});
    commands.Add({.id = "project.save",
                  .label = "Save Project",
                  .icon = editorui::Icon::Save,
                  .execute =
                      [this] {
                          if (m_project->SaveTagsAndLayers() && m_project->SaveUserState())
                          {
                              m_shell->GetToasts().Show(editorui::MessageSeverity::Success, "Project saved",
                                                        m_project->GetDescriptor().m_name);
                          }
                      },
                  .isEnabled = [this] { return !m_project->IsReadOnly(); }});
}

void EditorApplication::OpenOtherProject()
{
    const auto chosen = core::PlatformFileDialog::OpenFolders("Open Project");
    if (!chosen)
    {
        LeaveFor({}); // Without a dialog of the system, the Hub asks for the path.
        return;
    }
    if (chosen->empty())
    {
        return;
    }
    std::string error;
    const auto layout = core::ProjectLayout::Find(chosen->front(), {}, error);
    if (!layout)
    {
        m_shell->GetDialogs().ShowMessage("Open Project", error, editorui::MessageSeverity::Error);
        return;
    }
    LeaveFor(ProjectArguments(layout->GetRoot(), {}));
}

void EditorApplication::LeaveFor(std::vector<std::string> arguments)
{
    const auto leave = [this, arguments = std::move(arguments)] {
        m_launch = arguments;
        m_shell->SetQuitGuard({}); // Already asked.
        m_shell->RequestQuit();
    };
    if (!m_documentCommands)
    {
        ConfirmSettings(leave);
        return;
    }
    ConfirmSettings([this, leave] { m_documentCommands->ConfirmChanges(leave); });
}

} // namespace reality::editorapp
