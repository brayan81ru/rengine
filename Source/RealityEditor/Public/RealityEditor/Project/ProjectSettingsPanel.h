#pragma once

#include <RealityEditor/Console/CVarList.h>
#include <RealityEditor/Documents/ISettingsEditor.h>
#include <RealityEditor/Project/ProjectSettingsPanelDesc.h>
#include <RealityEditor/Project/RenderSettingsSection.h>
#include <RealityEditor/Project/StartupCVars.h>

#include <memory>
#include <string>
#include <string_view>

namespace reality::editor
{

class ProjectSettingsDocument;

// The content of the panel "Project", with the groups of the previous editor in their order:
//
//   Project         File and Assets, only to read, and Name.
//   Application     The window of the game: engine::GameWindowSettings and r.Swapchain.VSync. "Used by the game when it starts".
//   Rendering       The quality profile and RenderSettingGroups, see RenderSettingsSection.
//   Shader Compilation  When the pipelines of the game are compiled, and its cache: r.Pipelines.* and r.PipelineCache.*.
//   Startup         The startup scene, chosen with AssetPicker, and "Set as Start Scene" for the one that is open.
//   Tags & Layers   The list of tags with add and remove, and the 32 layers.
//   Engine Settings The CVars. Without a search, those of the Project layer; with one, all that match, to override them.
//
// The rows are those of PropertyTree over ProjectPropertySource. A CVar that a stronger layer hides says it below its row, and
// a StartupOnly one, that it needs a restart. After Apply, a notice stays at the top while StartupCVars::GetChanged is not
// empty. In a project open as read only, everything is shown and nothing can be edited.
//
// Ownership: the application. Threads: the Game Thread.
class ProjectSettingsPanel final : public ISettingsEditor
{
public:
    // Opens the document. If it cannot be read, the panel says why and offers to try again.
    explicit ProjectSettingsPanel(ProjectSettingsPanelDesc desc);
    ~ProjectSettingsPanel() override;

    void Draw(); // The content of its window.

    std::string_view GetSettingsName() const noexcept override { return "project settings"; }
    bool HasUnappliedChanges() const override;
    bool ApplyChanges() override;
    void DiscardChanges() override;
    void Undo() override;
    void Redo() override;
    void EndFrame() override;

private:
    void Load();
    void DrawProject();
    void DrawApplication();
    void DrawRendering();
    void DrawStartup();
    void DrawShaderCompilation();
    void DrawTagsAndLayers();
    void DrawCVars();

    ProjectSettingsPanelDesc m_desc;
    StartupCVars m_startup;
    RenderSettingsSection m_rendering;
    std::unique_ptr<ProjectSettingsDocument> m_document; // Null: m_message says why.
    CVarList m_list;
    std::string m_message;
    std::string m_search;
    std::string m_newTag;
};

} // namespace reality::editor
