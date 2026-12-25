#pragma once

#include <RealityEditor/Project/ProjectHubDesc.h>

#include <memory>
#include <optional>

namespace reality::editorui
{
class DialogManager;
}

namespace reality::editor
{

// The window of the editor without a project, with the aspect of the Hub of the previous editor: recent projects with search,
// samples, create from a template, open from the disk.
//
// It only chooses. Opening is of the application, which saves the list and starts the editor again with --project; that is
// also what "Open Project" does while there is one open.
//
// Ownership: the application. dialogs must outlive it. Threads: the Game Thread.
class ProjectHub
{
public:
    ProjectHub(ProjectHubDesc desc, editorui::DialogManager& dialogs);
    ~ProjectHub();

    ProjectHub(const ProjectHub&) = delete;
    ProjectHub& operator=(const ProjectHub&) = delete;

    // The whole window, once per frame of Dear ImGui. The project that the user has just chosen or created, whose
    // Project.rproject could be read.
    std::optional<RecentProject> Draw();

    // Once per frame, outside of the one of Dear ImGui: the dialogs of the system, which are modal.
    void ShowPendingDialog();

    // With what the user removed; the application writes it when it changes.
    const RecentProjects& GetRecent() const noexcept;

    // The button "Quit" was pressed.
    bool IsQuitRequested() const noexcept;

private:
    struct Impl;
    std::unique_ptr<Impl> m_impl;
};

} // namespace reality::editor
