#pragma once

#include "EditorExitCode.h"
#include "EditorProxy.h"

#include <RealityCore/Formats/AssetId.h>
#include <RealityCore/Math/Glm.h>
#include <RealityEditor/Application/EditorOptions.h>
#include <RealityEditor/Project/EditorProject.h>
#include <RealityEngine/Stats/FrameStats.h>
#include <RealityRenderCore/RenderThread/ProxyBuffer.h>

#include <chrono>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <unordered_set>
#include <vector>

namespace reality::core
{
class CVarRegistry;
class InputSystem;
class ThreadPool;
}

namespace reality::editor
{
class AssetBrowserPanel;
class AssetCatalog;
class AssetInspector;
class AssetPicker;
class SceneOpenDialog;
class ConsolePanel;
class CookQueue;
class DeployPanel;
class ProjectSettingsPanel;
class ISettingsEditor;
class GizmoToolbar;
class SceneDocument;
class SceneDocumentCommands;
class SceneRecovery;
class TransformGizmo;
class CVarPanel;
class ProjectHub;
class EditorImGuiCustomization;
class EditorLayoutFile;
class EditorShell;
class HierarchyPanel;
class InspectorPanel;
class InspectorRegistry;
class SceneEditState;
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
class ImGuiSession;
}

namespace reality::rendercore
{
class RenderThread;
}

namespace reality::rhi
{
class PipelineCacheFile;
struct DeviceMessageCounters;
}

namespace reality::editorapp
{

class BrandingAssets;
class EditorFrameRenderer;
class EditorGraphics;
class EditorPaths;
class EditorRenderer;
class SplashScreen;
class WindowScreenshot;

// The start and the frame loop of the editor. The main thread is the Game Thread; a RenderThread draws. It only joins the
// pieces: what a panel or a command does lives in RealityEditor.
//
// The frame, between RenderThread::BeginFrame and EndFrame:
//   PollEvents, InputSystem::Update, ImGuiSession::BeginFrame, CVarRegistry::DispatchChanges,
//   EditorShell::BeginFrame, SceneViewport::Draw, EditorShell::EndFrame,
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
//
// Threads: main thread.
class EditorApplication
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
    using Clock = std::chrono::steady_clock;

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
    // The editors of settings that there are.
    std::vector<editor::ISettingsEditor*> GetSettingsEditors() const;
    void AddToScene(core::AssetId mesh, const glm::dvec3& position);
    void DropOnViewport(); // A mesh dragged from the browser.
    // EditorImport.cpp: the queue of the cooker and what happens with its results.
    void CreateImportTools();
    void ImportWithDialog(bool isFolder);
    void Import(std::vector<std::filesystem::path> files);
    void UpdateImport();
    void CookUncooked(); // The sources that the manifest does not have, once each.
    void RunImportOptions(); // --import and --add.
    bool IsImporting() const; // For --screenshot, which waits.
    // Asks about the settings that were not applied, one editor after another from first.
    void ConfirmSettings(std::function<void()> proceed, std::size_t first = 0);
    void SelectFromOptions(); // --select
    void SelectAssetsFromOptions(); // --select-asset, once the catalog has them.
    void AddCommands();
    void AddPanels();
    void AddStatusItems();
    void AddBranding(); // The logo of the menu bar and "About".
    EditorExitCode RunLoop();
    // false to stop, with the reason in m_exitCode.
    bool HandleRenderStatus();
    void UpdateFrame(EditorProxy& proxy);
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
    std::unique_ptr<EditorGraphics> m_graphics;
    std::unique_ptr<core::ThreadPool> m_workers;
    std::unique_ptr<rhi::PipelineCacheFile> m_pipelineCache; // Null if the user has no data folder.
    std::unique_ptr<WindowScreenshot> m_screenshot;
    std::unique_ptr<EditorRenderer> m_renderer;
    std::unique_ptr<EditorFrameRenderer> m_frameRenderer;
    std::unique_ptr<editorui::EditorTheme> m_theme;
    std::unique_ptr<editor::EditorImGuiCustomization> m_customization;
    std::unique_ptr<engine::ImGuiSession> m_imgui;
    std::unique_ptr<core::InputSystem> m_input;
    std::unique_ptr<editor::SceneSession> m_scene; // Null without cooked assets.
    // Before the shell, which draws them.
    std::unique_ptr<editor::ConsolePanel> m_console;
    std::unique_ptr<editor::CVarPanel> m_cvarPanel;
    // Without a scene, none of these.
    std::unique_ptr<editor::SceneEditState> m_editState;
    std::unique_ptr<editor::InspectorRegistry> m_inspectors;
    std::unique_ptr<editor::InspectorPanel> m_inspector;
    std::unique_ptr<editor::HierarchyPanel> m_hierarchy;
    std::unique_ptr<editor::SceneIconTool> m_icons;
    std::unique_ptr<editor::SelectionTool> m_selectionTool;
    std::unique_ptr<editor::TransformGizmo> m_gizmo;
    std::unique_ptr<editor::GizmoToolbar> m_gizmoToolbar;
    std::unique_ptr<editor::SceneDocument> m_document;
    std::unique_ptr<editor::SceneRecovery> m_recovery;
    std::unique_ptr<editor::SceneDocumentCommands> m_documentCommands;
    std::unique_ptr<editor::AssetCatalog> m_assetCatalog; // Its scan runs in m_workers.
    std::unique_ptr<editor::AssetPicker> m_assetPicker;
    std::unique_ptr<editor::AssetBrowserPanel> m_assetBrowser;
    std::unique_ptr<editor::AssetInspector> m_assetInspector; // With m_assetBrowser.
    std::unique_ptr<editor::SceneOpenDialog> m_openDialog;
    std::unique_ptr<editor::ProjectSettingsPanel> m_projectSettings;
    std::unique_ptr<editor::DeployPanel> m_deploy;
    std::unique_ptr<editor::CookQueue> m_cook; // Null without cooker, and in a read only run with cooked assets.
    std::unique_ptr<editor::ProjectHub> m_hub; // Only without a project.
    std::unordered_set<std::uint64_t> m_requestedCooks; // Ids that CookUncooked has asked for.
    std::function<void()> m_pendingDialog{}; // Of the system, opened between two frames.
    std::uint64_t m_checkedGeneration = 0; // Of the catalog, for CookUncooked.
    bool m_hasImportedFromOptions = false;
    bool m_hasAddedFromOptions = false;
    std::unique_ptr<BrandingAssets> m_branding; // Null without cooked branding.
    std::unique_ptr<SplashScreen> m_splash;
    std::unique_ptr<editor::EditorShell> m_shell;
    std::unique_ptr<editor::EditorLayoutFile> m_layoutFile;
    std::unique_ptr<editor::SceneViewport> m_viewport;
    rendercore::ProxyBuffer<EditorProxy> m_proxies; // Its handles are released before the loader of the scene.
    EditorExitCode m_exitCode = EditorExitCode::Success;
    Clock::time_point m_previousFrame;
    engine::FrameStats m_stats; // The last ones of the Render Thread.
    float m_frameSeconds = 0.0f; // Smoothed, for the status bar.
    bool m_isWindowShown = false;
    bool m_hasSelectedAssets = false; // Of --select-asset.
    std::string m_projectName;
    std::uint64_t m_sceneGeneration = 0; // Of the scene whose camera was taken.
    std::uint32_t m_readyFrames = 0; // For --screenshot-frames.
    // The last one: it is destroyed first, and its thread uses the members above.
    std::unique_ptr<rendercore::RenderThread> m_renderThread;
};

} // namespace reality::editorapp
