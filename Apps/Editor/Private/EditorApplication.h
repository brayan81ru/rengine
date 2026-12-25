#pragma once

#include <RealityEditor/MaterialGraph/GraphShaderJobDesc.h>

#include "EditorExitCode.h"

#include <RealityEditor/Assets/AssetPathChange.h>
#include <RealityCore/Formats/AssetId.h>
#include <RealityCore/Math/Glm.h>
#include <RealityEditor/Application/EditorOptions.h>
#include <RealityEditor/Project/EditorProject.h>
#include <RealityEngine/Application/IApplicationClient.h>

#include <chrono>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <unordered_set>
#include <utility>
#include <vector>

namespace reality::core
{
class CVarRegistry;
class InputSystem;
class MaterialShaderRegistry;
}

namespace reality::assetmeta
{
class MaterialNodeLibrary;
}

namespace reality::editor
{
struct GraphFragment;
class AssetBrowserPanel;
class AssetCatalog;
class AssetDocumentHost;
class IAssetDocument;
struct AssetDocumentContext;
class AssetInspector;
class AssetPicker;
class AssetThumbnails;
class SceneOpenDialog;
class ConsolePanel;
class CookQueue;
class DeployPanel;
class GameExport;
class ProjectSettingsPanel;
class ISettingsEditor;
class GizmoToolbar;
class SceneDocument;
class SceneDocumentCommands;
class SceneRecovery;
class TransformGizmo;
class CVarPanel;
class ProfilerPanel;
class ProjectHub;
class EditorImGuiCustomization;
class EditorLayoutFile;
class EditorShell;
class HierarchyPanel;
class InspectorPanel;
class InspectorRegistry;
class SceneEditState;
class MaterialDrop;
class ViewportProjection;
struct ViewportRay;
class SceneIconTool;
class SelectionTool;
class SceneSession;
class SceneViewport;
}

namespace reality::editorui
{
class EditorTheme;
}

namespace reality::engine
{
class ApplicationHost;
class ImageCapture;
class ImGuiSession;
class World;
}

namespace reality::rhi
{
struct DeviceMessageCounters;
}

namespace reality::editorapp
{

class BrandingAssets;
class EditorPaths;
class SplashScreen;
class WindowScreenshot;

// The start and the frame of the editor, on an engine::ApplicationHost, which has the window, the Render Thread, the renderer
// and the loop, the same as the game. It only joins the pieces: what a panel or a command does lives in RealityEditor.
//
// The frame, in Update:
//   InputSystem::Update, ImGuiSession::BeginFrame, CVarRegistry::DispatchChanges,
//   EditorShell::BeginFrame, SceneViewport::Draw, EditorShell::EndFrame,
// With the document of an asset active, AssetDocumentHost takes the place of the viewport, before EditorShell::BeginFrame,
// so that the inspector has its details, and the extraction is that of its preview.
//   SceneSession::Update and Extract, ImGuiSession::EndFrame.
//
// Without a project it is the Project Hub, which ends with what GetLaunch says. With one, its assets are cooked first if
// there are none, behind the splash. Without them there is no SceneSession: the viewport says why it is empty. A --scene that
// cannot be opened is a dialog, or with --screenshot, a failure.
//
// It needs Dear ImGui: with sys.ImGui.Enabled off, Run fails and says so.
//
// CVars, besides those of its parts:
// - sys.Editor.ExitAfterFrames: quits after that many frames, for unattended runs. 0: never.
// - sys.Editor.IdleSleep: milliseconds of pause of a frame that cannot be presented. Defaults to 10.
// - sys.Editor.Window.Width, .Height: of the window at the start. StartupOnly.
//
// Threads: main thread.
class EditorApplication final : private engine::IApplicationClient
{
public:
    // project: null for the Hub, which then shows hubError. It must outlive the application.
    EditorApplication(core::CVarRegistry& registry, rhi::DeviceMessageCounters& counters, editor::EditorOptions options,
                      editor::EditorProject* project, std::string hubError) noexcept;
    ~EditorApplication();

    EditorApplication(const EditorApplication&) = delete;
    EditorApplication& operator=(const EditorApplication&) = delete;

    // Runs until the user quits.
    EditorExitCode Run(const EditorPaths& paths);

    // After Run: the arguments of the editor that must take over, if any.
    const std::optional<std::vector<std::string>>& GetLaunch() const noexcept { return m_launch; }

private:
    EditorExitCode Initialize(const EditorPaths& paths);
    bool InitializeInterface(const EditorPaths& paths);
    void CreateEditor(); // Everything of a project, once its assets are there.
    // EditorHub.cpp
    void CreateHub(const EditorPaths& paths);
    void UpdateHub();
    void RememberProject(); // In the recent ones of the Hub.
    void AddProjectCommands();
    void OpenOtherProject();
    void LeaveFor(std::vector<std::string> arguments); // Asks about the changes first.
    // EditorProjectAssets.cpp
    void PrepareAssets(const EditorPaths& paths);
    void UpdatePreparing();
    void OpenStartScene();
    void UpdateProjectScene();
    void SaveSceneFromOptions(); // --save-scene
    void CreateEditingTools(); // With a scene: selection, undo, inspector and tools of the viewport.
    void CreateDocument(); // With a scene: the file commands and the recovery copy.
    void CreateAssetTools(); // With a scene: catalog, browser, fields and drops.
    void CreateSettingsPanels(); // Project and Deploy.
    // EditorDocuments.cpp
    void CreateDocuments(); // With the asset tools.
    void AddDocumentCommands();
    void UpdateDocuments(); // --open-asset, and what was cooked again.
    void DrawDocumentTabs();
    void DrawDocument(float seconds); // The active one, if any, which is then m_drawnDocument.
    void ExtractDocument(engine::FrameProxy& proxy); // Of m_drawnDocument.
    void ExtractThumbnail(engine::FrameProxy& proxy); // After the scene or the document, in every such frame.
    // The editors of settings that there are.
    std::vector<editor::ISettingsEditor*> GetSettingsEditors() const;
    void AddToScene(core::AssetId mesh, const glm::dvec3& position);
    void DropOnViewport();
    bool DrawMaterialTarget(const editor::ViewportProjection& projection, const editor::ViewportRay& ray);
    static void DrawPlacement(const editor::ViewportProjection& projection, const glm::dvec3& position);
    void DragFromOptions();
    void ClickFromOptions(); // A mesh dragged from the browser.
    // EditorImport.cpp: the queue of the cooker and what happens with its results.
    void CreateImportTools();
    void ImportWithDialog(bool isFolder);
    void Import(std::vector<std::filesystem::path> files);
    void UpdateImport();
    void CookUncooked(); // The sources that the manifest does not have, once each.
    void RunImportOptions(); // --import and --add.
    bool IsImporting() const; // For --screenshot, which waits.
    // EditorExport.cpp: the export of the game.
    std::unique_ptr<editor::GameExport> MakeExport() const; // Null without cooker or read only.
    void RequestExport(std::string profile, std::filesystem::path output); // Asks about the changes first.
    void ChooseExportFolder(std::string profile);
    void UpdateExport();
    // Asks about the settings that were not applied, one editor after another from first.
    void ConfirmSettings(std::function<void()> proceed, std::size_t first = 0);
    void ConfirmEditors(std::vector<editor::ISettingsEditor*> editors, std::function<void()> proceed,
                        std::size_t first);
    // EditorFileChanges.cpp: what moving, renaming and deleting sources means for what is open.
    void AddAssetCommands(); // F2, Ctrl+D and Del in the content browser.
    void ChangeFiles(std::vector<editor::AssetPathChange> changes, std::function<bool()> apply);
    void UpdateFileChange(); // Does the one that waits, once nothing reads the sources.
    void ApplyFileChange();
    std::vector<std::string> FindOpenUsers(std::span<const core::AssetId> assets);
    void RunAssetAction(); // --asset-action
    void SelectFromOptions(); // --select
    void SelectAssetsFromOptions(); // --select-asset, once the catalog has them.
    void AddCommands();
    void AddPanels();
    void AddStatusItems();
    void AddBranding(); // The logo of the menu bar and "About".
    EditorExitCode RunLoop();
    bool Update(const engine::ApplicationFrame& frame, engine::FrameProxy& proxy) override;
    void WarnAboutUserSettings() const; // Those of the user that make the viewport differ from the game.
    // Takes the camera of the scene when another one has been opened.
    void UpdateScene();
    bool IsScreenshotFrame();

    core::CVarRegistry& m_registry;
    rhi::DeviceMessageCounters& m_counters;
    editor::EditorOptions m_options;
    editor::EditorProject* m_project; // Null for the Hub.
    std::string m_hubError;
    std::optional<std::vector<std::string>> m_launch;
    std::size_t m_recentCount = 0; // Of the Hub, to save what is removed.
    std::filesystem::path m_cookedDirectory; // Where the assets are at the start.
    std::filesystem::path m_cookIndex;
    std::string m_prepareError;
    std::string m_pendingScene; // Startup scene that the catalog has to find.
    std::filesystem::path m_trackedScene; // The last one remembered.
    bool m_isPreparing = false; // The first cook, before there is a scene.
    bool m_isEditorPending = false;
    bool m_hasSavedScene = false;
    // Declaration order matters: they are destroyed in reverse order.
    std::unique_ptr<engine::ApplicationHost> m_host; // The workers, the device and the renderer: everything below uses them.
    std::unique_ptr<WindowScreenshot> m_screenshot;
    std::unique_ptr<engine::ImageCapture> m_capture; // sys.Capture.File: the scene, to compare it with the game.
    std::unique_ptr<editorui::EditorTheme> m_theme;
    std::unique_ptr<editor::EditorImGuiCustomization> m_customization;
    std::unique_ptr<engine::ImGuiSession> m_imgui;
    std::unique_ptr<core::InputSystem> m_input;
    std::unique_ptr<editor::SceneSession> m_scene; // Null without cooked assets.
    // Before the shell, which draws them.
    std::unique_ptr<editor::ConsolePanel> m_console;
    std::unique_ptr<editor::CVarPanel> m_cvarPanel;
    std::unique_ptr<editor::ProfilerPanel> m_profiler;
    bool m_isProfilerDrawn = false; // In the last frame: neither hidden nor behind another tab.
    // Without a scene, none of these.
    std::unique_ptr<editor::SceneEditState> m_editState;
    std::unique_ptr<editor::InspectorRegistry> m_inspectors;
    std::unique_ptr<editor::InspectorPanel> m_inspector;
    std::unique_ptr<editor::HierarchyPanel> m_hierarchy;
    std::unique_ptr<editor::MaterialDrop> m_materialDrop;
    std::unique_ptr<editor::SceneIconTool> m_icons;
    std::unique_ptr<editor::SelectionTool> m_selectionTool;
    std::unique_ptr<editor::TransformGizmo> m_gizmo;
    std::unique_ptr<editor::GizmoToolbar> m_gizmoToolbar;
    std::unique_ptr<editor::SceneDocument> m_document;
    std::unique_ptr<editor::SceneRecovery> m_recovery;
    std::unique_ptr<editor::SceneDocumentCommands> m_documentCommands;
    std::unique_ptr<editor::AssetCatalog> m_assetCatalog; // Its scan runs in the workers of m_host.
    std::unique_ptr<editor::AssetThumbnails> m_thumbnails; // Before what draws them.
    std::unique_ptr<editor::AssetPicker> m_assetPicker;
    std::unique_ptr<editor::AssetBrowserPanel> m_assetBrowser;
    std::unique_ptr<editor::AssetInspector> m_assetInspector; // With m_assetBrowser.
    // With m_assetBrowser. In this order: the documents use the context, and it the registry.
    std::unique_ptr<core::MaterialShaderRegistry> m_materialShaders;
    std::unique_ptr<assetmeta::MaterialNodeLibrary> m_materialNodes; // After the shaders, before the documents.
    std::unique_ptr<editor::GraphFragment> m_graphClipboard; // Copied nodes go from one tab to another.
    editor::GraphShaderJobDesc m_graphShaderJob{}; // Without the shaders nor the timeout.
    std::unique_ptr<editor::AssetDocumentContext> m_documentContext;
    std::unique_ptr<editor::AssetDocumentHost> m_documents;
    std::unique_ptr<engine::World> m_emptyWorld; // For a preview without one.
    editor::IAssetDocument* m_drawnDocument = nullptr; // In this frame. Alive until AssetDocumentHost::EndFrame.
    std::uint64_t m_documentGeneration = 0; // Of the catalog.
    bool m_hasOpenedAssets = false; // Of --open-asset.
    std::unique_ptr<editor::SceneOpenDialog> m_openDialog;
    std::unique_ptr<editor::ProjectSettingsPanel> m_projectSettings;
    std::unique_ptr<editor::GameExport> m_export; // Before the panel, which shows it.
    std::unique_ptr<editor::DeployPanel> m_deploy;
    std::unique_ptr<editor::CookQueue> m_cook; // Null without cooker, and in a read only run with cooked assets.
    std::unique_ptr<editor::ProjectHub> m_hub; // Only without a project.
    std::unordered_set<std::uint64_t> m_requestedCooks; // Ids that CookUncooked has asked for.
    std::function<void()> m_pendingDialog{}; // Of the system, opened between two frames.
    std::vector<editor::AssetPathChange> m_fileChanges{};
    std::function<bool()> m_applyFileChange{}; // Of m_fileChanges; waits for the cook and the export.
    bool m_hasRunAssetAction = false; // Of --asset-action.
    std::optional<std::pair<std::string, std::filesystem::path>> m_pendingExport; // Profile and output; waits for the cook.
    std::uint64_t m_checkedGeneration = 0; // Of the catalog, for CookUncooked.
    bool m_hasImportedFromOptions = false;
    bool m_hasAddedFromOptions = false;
    std::unique_ptr<BrandingAssets> m_branding; // Null without cooked branding.
    std::unique_ptr<SplashScreen> m_splash;
    std::unique_ptr<editor::EditorShell> m_shell;
    std::unique_ptr<editor::EditorLayoutFile> m_layoutFile;
    std::unique_ptr<editor::SceneViewport> m_viewport;
    EditorExitCode m_exitCode = EditorExitCode::Success;
    float m_frameSeconds = 0.0f; // Smoothed, for the status bar.
    bool m_hasSelectedAssets = false; // Of --select-asset.
    std::string m_projectName;
    std::uint64_t m_sceneGeneration = 0; // Of the scene whose camera was taken.
    std::uint32_t m_readyFrames = 0; // For --screenshot-frames.
};

} // namespace reality::editorapp
