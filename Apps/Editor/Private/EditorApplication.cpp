#include "EditorApplication.h"

#include "BrandingAssets.h"
#include "EditorLog.h"
#include "EditorPaths.h"
#include "SplashScreen.h"
#include "WindowScreenshot.h"

#include <RealityCore/CVar/CVar.h>
#include <RealityCore/Formats/PipelineSetFormat.h>
#include <RealityCore/Input/InputSystem.h>
#include <RealityAssetMeta/MaterialGraph/MaterialNodeLibrary.h>
#include <RealityCore/Material/MaterialShaderRegistry.h>
#include <RealityEditor/NodeGraph/GraphFragment.h>
#include <RealityCore/Log/Log.h>
#include <RealityCore/Platform/FileSystem.h>
#include <RealityCore/Threading/ThreadPool.h>
#include <RealityEditor/Application/EditorLayoutFile.h>
#include <RealityEditor/Assets/AssetBrowserPanel.h>
#include <RealityEditor/Assets/AssetCatalog.h>
#include <RealityEditor/Assets/AssetDrag.h>
#include <RealityEditor/Assets/AssetDragPayload.h>
#include <RealityEngine/RenderBridge/MeshComponent.h>
#include <RealityEngine/RenderBridge/RenderMeshInfo.h>
#include <RealityEngine/Transform/TransformHierarchy.h>
#include <RealityEditor/Assets/AssetInspector.h>
#include <RealityEditor/Assets/AssetPicker.h>
#include <RealityEditor/Assets/SceneOpenDialog.h>
#include <RealityEditor/Documents/AssetDocumentContext.h>
#include <RealityEditor/Documents/AssetDocumentHost.h>
#include <RealityEditor/Documents/IAssetDocument.h>
#include <RealityEditor/Import/CookProgressOverlay.h>
#include <RealityEditor/Import/CookQueue.h>
#include <RealityEditor/Import/CookWorkspace.h>
#include <RealityEditor/Scene/SceneOperations.h>
#include <RealityEditor/Viewport/ViewportProjection.h>
#include <RealityEditor/Application/EditorMenus.h>
#include <RealityEditor/Application/EditorShell.h>
#include <RealityEditor/Application/SceneEditCommands.h>
#include <RealityEditor/Commands/SceneEditState.h>
#include <RealityEditor/Deploy/DeployPanel.h>
#include <RealityEditor/Deploy/DeployPanelDesc.h>
#include <RealityEditor/Deploy/GameExport.h>
#include <RealityCore/Platform/PlatformProcess.h>
#include <RealityEditor/Documents/ISettingsEditor.h>
#include <RealityEditor/Project/ProjectSettingsPanel.h>
#include <RealityEditor/Project/ProjectSettingsPanelDesc.h>
#include <RealityEditor/Documents/SceneDocument.h>
#include <RealityEditor/Documents/SceneDocumentCommands.h>
#include <RealityEditor/Documents/SceneRecovery.h>
#include <RealityEditor/Gizmos/GizmoToolbar.h>
#include <RealityEditor/Gizmos/TransformGizmo.h>
#include <RealityEditor/Hierarchy/HierarchyPanel.h>
#include <RealityEditor/Inspector/InspectorPanel.h>
#include <RealityEditor/Inspector/InspectorRegistry.h>
#include <RealityEditor/Inspector/StandardInspectors.h>
#include <RealityEditor/Scene/EntityAppearance.h>
#include <RealityEditor/Viewport/MaterialDrop.h>
#include <RealityEditor/Viewport/SceneIconTool.h>
#include <RealityEditor/Viewport/SelectionTool.h>
#include <RealityEngine/Scene/World.h>
#include <RealityEngine/Serialization/SceneContext.h>
#include <RealityEngine/Serialization/SceneEntityIds.h>
#include <RealityEditor/Project/ProjectHub.h>
#include <RealityEditor/Console/CVarPanel.h>
#include <RealityEditor/Console/ConsolePanel.h>
#include <RealityEditor/Panels/PlaceholderPanel.h>
#include <RealityEditor/Profiler/ProfilerPanel.h>
#include <RealityEditor/Scene/SceneSession.h>
#include <RealityEditor/Selection/SelectionMarks.h>
#include <RealityEditor/UI/EditorImGuiCustomization.h>
#include <RealityEditor/Viewport/SceneViewport.h>
#include <RealityEditor/Thumbnails/AssetThumbnails.h>
#include <RealityEditorUI/Theme/EditorTheme.h>
#include <RealityEditorUI/Icons/IconDrawing.h>
#include <RealityEditorUI/Theme/FontScope.h>
#include <RealityEditorUI/Widgets/Button.h>
#include <RealityEngine/Application/ApplicationFrame.h>
#include <RealityEngine/Application/ApplicationHost.h>
#include <RealityEngine/Application/FrameProxy.h>
#include <RealityEngine/Application/GraphicsHost.h>
#include <RealityEngine/Application/ImageCapture.h>
#include <RealityEngine/ImGui/ImGuiFrameDesc.h>
#include <RealityEngine/ImGui/ImGuiSession.h>
#include <RealityEngine/ImGui/ImGuiSessionDesc.h>
#include <RealityRHI/Device/Device.h>
#include <RealityRHI/Platform/Window.h>
#include <RealityRHI/Platform/WindowSystem.h>

#include <imgui.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <functional>
#include <string>
#include <string_view>
#include <utility>

namespace reality::editorapp
{
namespace
{

core::CVar<std::int32_t> CVarExitAfterFrames("sys.Editor.ExitAfterFrames", 0,
                                             "Quits after this many frames. 0: never.");
core::CVar<std::int32_t> CVarIdleSleep("sys.Editor.IdleSleep", 10,
                                       "Milliseconds of pause when nothing can be presented.");
core::CVar<float> CVarDropDistance("sys.Editor.Assets.DropDistance", 5.0f,
                                   "Meters in front of the camera where an asset is added without ground under it.");

core::CVar<std::int32_t> CVarWidth("sys.Editor.Window.Width", 1920, "Initial width of the window.",
                                   core::CVarFlags::StartupOnly);
core::CVar<std::int32_t> CVarHeight("sys.Editor.Window.Height", 1080, "Initial height of the window.",
                                    core::CVarFlags::StartupOnly);

constexpr std::uint64_t kScreenshotTag = 1; // engine::FrameProxy::m_tag of the frame of --screenshot.
constexpr std::int32_t kMinSide = 64;
constexpr std::int32_t kMaxSide = 16384;
constexpr float kMaxTimeStep = 0.1f; // Seconds: a longer frame does not move the camera further.
constexpr float kSmoothing = 0.05f; // Weight of each frame in the time that the status bar shows.

} // namespace

EditorApplication::EditorApplication(core::CVarRegistry& registry, rhi::DeviceMessageCounters& counters,
                                     editor::EditorOptions options, editor::EditorProject* project,
                                     std::string hubError) noexcept
    : m_registry(registry)
    , m_counters(counters)
    , m_options(std::move(options))
    , m_project(project)
    , m_hubError(std::move(hubError))
{
}

EditorApplication::~EditorApplication() = default;

EditorExitCode EditorApplication::Run(const EditorPaths& paths)
{
    const EditorExitCode initialized = Initialize(paths);
    return initialized == EditorExitCode::Success ? RunLoop() : initialized;
}

EditorExitCode EditorApplication::Initialize(const EditorPaths& paths)
{
    const auto side = [](std::int32_t value) {
        return static_cast<std::uint32_t>(std::clamp(value, kMinSide, kMaxSide));
    };
    engine::ApplicationHostDesc desc;
    desc.m_window.title = "Reality Studio";
    desc.m_window.visible = false; // Shown with its first frames.
    desc.m_window.size = {side(CVarWidth.Get()), side(CVarHeight.Get())};
    desc.m_shaderDirectory = paths.GetShaderDirectory();
    desc.m_pipelineCacheDirectory = EditorPaths::GetPipelineCacheDirectory();
    desc.m_idleMilliseconds = static_cast<std::uint32_t>(std::max(CVarIdleSleep.Get(), 0));
    desc.m_frameLimit = static_cast<std::uint64_t>(std::max(CVarExitAfterFrames.Get(), 0));
    engine::ApplicationStatus failure = engine::ApplicationStatus::Failure;
    m_host = engine::ApplicationHost::Create(std::move(desc), m_counters, failure);
    if (!m_host)
    {
        return failure == engine::ApplicationStatus::Unsupported ? EditorExitCode::Unsupported : EditorExitCode::Failure;
    }
    rhi::Device& device = m_host->GetGraphics().GetDevice();
    m_screenshot = std::make_unique<WindowScreenshot>(device, m_options.screenshot);
    m_capture = std::make_unique<engine::ImageCapture>(device);
    m_host->AddCapture(*m_screenshot);
    m_host->AddCapture(*m_capture);
    WarnAboutUserSettings();
    return InitializeInterface(paths) ? EditorExitCode::Success : EditorExitCode::Failure;
}

void EditorApplication::WarnAboutUserSettings() const
{
    // The settings of the project are the same in the viewport and in the game; those of the user of the editor are not.
    for (const core::ICVar* const cvar : m_registry.GetAll())
    {
        const std::string_view name = cvar->GetName();
        const bool isImage = (name.starts_with("r.") && !name.starts_with("r.Swapchain."))
            || name == "sys.Scalability.Profile";
        if (isImage && m_registry.GetActiveLayer(name) == core::CVarLayer::User)
        {
            REALITY_LOG(LogEditorApp, Warning,
                        "{} is set by the user of the editor: the viewport may differ from the game", name);
        }
    }
}

bool EditorApplication::InitializeInterface(const EditorPaths& paths)
{
    rhi::WindowSystem& windows = m_host->GetGraphics().GetWindowSystem();
    m_theme = std::make_unique<editorui::EditorTheme>();
    m_customization = std::make_unique<editor::EditorImGuiCustomization>(*m_theme);
    m_imgui = engine::ImGuiSession::Create(windows.GetInputSource(), windows.GetClipboard(),
                                           {.customization = m_customization.get(), .cursor = &windows.GetCursor()});
    if (!m_imgui)
    {
        REALITY_LOG(LogEditorApp, Error, "The editor needs Dear ImGui: sys.ImGui.Enabled is off");
        return false;
    }
    m_input = std::make_unique<core::InputSystem>(m_imgui->GetInputSource());
    // First, so that the console has what the scene says.
    m_console = std::make_unique<editor::ConsolePanel>(m_registry);
    m_cvarPanel = std::make_unique<editor::CVarPanel>(m_registry);
    m_profiler = std::make_unique<editor::ProfilerPanel>(m_registry, &m_host->GetGraphics().GetDevice());
    m_shell = std::make_unique<editor::EditorShell>();
    m_branding = BrandingAssets::Create(paths.GetRoot() / "Branding", m_host->GetWorkers(), m_imgui->GetImages());
    if (m_project == nullptr)
    {
        CreateHub(paths);
        return true;
    }
    m_projectName = m_project->GetDescriptor().m_name;
    m_viewport = std::make_unique<editor::SceneViewport>(m_imgui->GetImages(), *m_input, m_registry);
    m_splash = std::make_unique<SplashScreen>(m_options.screenshot.empty(), m_options.isSplashScreenshot);
    RememberProject();
    PrepareAssets(paths);
    if (!m_isPreparing)
    {
        CreateEditor();
    }
    return true;
}

void EditorApplication::CreateEditor()
{
    m_isEditorPending = false;
    if (!m_cookedDirectory.empty())
    {
        m_host->PrewarmPipelines(m_cookedDirectory / core::PipelineSetFormat::kFileName);
        m_scene = editor::SceneSession::Create(m_cookedDirectory, m_host->GetWorkers());
    }
    // Before the menus, which keep the commands that already exist.
    CreateEditingTools();
    CreateDocument();
    CreateAssetTools();
    CreateSettingsPanels();
    // Without a scene there may still be settings that were not applied.
    m_shell->SetQuitGuard([this](std::function<void()> quit) {
        ConfirmSettings([this, quit = std::move(quit)] {
            m_documentCommands ? m_documentCommands->ConfirmChanges(quit) : quit();
        });
    });
    AddProjectCommands();
    AddCommands();
    AddBranding();
    AddPanels();
    AddStatusItems();
    m_layoutFile = std::make_unique<editor::EditorLayoutFile>(
        m_shell->GetPanels(), m_options.isDefaultLayout ? std::filesystem::path() : EditorPaths::GetLayoutFile());
    m_layoutFile->Load();
    if (!m_options.panel.empty())
    {
        m_shell->GetPanels().Focus(m_options.panel);
    }
    m_shell->GetGallery().SetOpen(m_options.isGalleryOpen);
    if (m_documentCommands)
    {
        m_documentCommands->OfferRecovery([this] { OpenStartScene(); });
    }
    if (m_options.screenshot.empty())
    {
        if (const std::string warning = m_project->GetVersionWarning(REALITY_EDITOR_VERSION); !warning.empty())
        {
            m_shell->GetDialogs().ShowMessage("Newer Project", warning, editorui::MessageSeverity::Warning);
        }
        if (!m_prepareError.empty())
        {
            m_shell->GetDialogs().ShowMessage("Cooking failed", m_prepareError, editorui::MessageSeverity::Error);
        }
    }
    else if (!m_prepareError.empty())
    {
        m_exitCode = EditorExitCode::Failure;
    }
}

void EditorApplication::CreateEditingTools()
{
    if (!m_scene)
    {
        return;
    }
    m_editState = std::make_unique<editor::SceneEditState>(*m_scene);
    m_inspectors = std::make_unique<editor::InspectorRegistry>();
    editor::StandardInspectors::Register(*m_inspectors);
    m_inspector = std::make_unique<editor::InspectorPanel>(*m_editState, *m_inspectors, m_shell->GetDialogs(),
                                                           &m_project->GetLayers(), &m_project->GetTags());
    m_hierarchy = std::make_unique<editor::HierarchyPanel>(*m_editState, m_shell->GetCommands());
    m_hierarchy->SetMeshDrop([this](core::AssetId mesh) {
        const editor::EditorCamera& camera = m_viewport->GetCamera();
        AddToScene(mesh, camera.GetPosition() + camera.GetForward() * double{CVarDropDistance.Get()});
    });
    m_icons = std::make_unique<editor::SceneIconTool>(*m_editState);
    m_selectionTool =
        std::make_unique<editor::SelectionTool>(*m_editState, &m_scene->GetPickMeshes(), m_icons.get());
    // In order of right to the mouse: the gizmo first.
    m_gizmo = std::make_unique<editor::TransformGizmo>(*m_editState);
    if (!m_options.gizmo.empty())
    {
        m_gizmo->GetSettings().tool = m_options.gizmo == "rotate" ? editor::GizmoTool::Rotate
            : m_options.gizmo == "scale"                          ? editor::GizmoTool::Scale
                                                                  : editor::GizmoTool::Translate;
    }
    if (m_options.gizmoSpace == "local")
    {
        m_gizmo->GetSettings().space = editor::GizmoSpace::Local;
    }
    m_materialDrop = std::make_unique<editor::MaterialDrop>(*m_editState, *m_scene, &m_scene->GetPickMeshes());
    m_viewport->AddTool(*m_gizmo);
    m_viewport->AddTool(*m_icons);
    m_viewport->AddTool(*m_selectionTool);
    m_gizmoToolbar = std::make_unique<editor::GizmoToolbar>(*m_gizmo, m_shell->GetCommands(), m_registry);
    m_gizmoToolbar->AddCommands();
    m_viewport->GetToolbar().AddTool([this] { m_gizmoToolbar->Draw(); });
    editor::SceneEditCommands::Add(m_shell->GetCommands(), *m_editState, m_viewport->GetCamera(),
                                   m_shell->GetDialogs(), m_shell->GetToasts());
}

void EditorApplication::CreateDocument()
{
    if (!m_scene)
    {
        return;
    }
    // Unattended runs neither offer nor write copies.
    std::filesystem::path recovery = m_options.screenshot.empty() && !m_project->IsReadOnly()
        ? m_project->GetLayout().GetRecoveryDirectory()
        : std::filesystem::path();
    if (!recovery.empty() && !core::FileSystem::CreateDirectories(recovery))
    {
        recovery.clear();
    }
    m_document = std::make_unique<editor::SceneDocument>(*m_scene, *m_editState);
    m_recovery = std::make_unique<editor::SceneRecovery>(*m_document, m_host->GetWorkers(), std::move(recovery));
    m_documentCommands = std::make_unique<editor::SceneDocumentCommands>(*m_document, *m_recovery,
                                                                         m_shell->GetDialogs(), m_shell->GetToasts());
    m_documentCommands->SetSaveFolder(m_project->GetLayout().GetAssetDirectory() / "Scenes");
    m_documentCommands->Add(m_shell->GetCommands());
}

void EditorApplication::CreateAssetTools()
{
    if (!m_scene)
    {
        return;
    }
    editor::AssetCatalogDesc desc;
    desc.m_cookedDirectory = m_cookedDirectory;
    desc.m_indexFile = m_cookIndex;
    desc.m_roots.push_back({m_project->GetLayout().GetAssetDirectory(), {}});
    desc.m_policyFile = m_project->GetLayout().GetCookPolicyFile();
    CreateImportTools();
    m_assetCatalog = std::make_unique<editor::AssetCatalog>(std::move(desc), m_host->GetWorkers());
    m_thumbnails = std::make_unique<editor::AssetThumbnails>(editor::AssetThumbnailsDesc{
        .images = m_imgui->GetImages(),
        .results = m_host->GetOffscreenImages(),
        .workers = m_host->GetWorkers(),
        .directory = m_project->GetLayout().GetEditorCookDirectory() / "Thumbnails",
        .isReadOnly = m_project->IsReadOnly()});
    m_assetPicker = std::make_unique<editor::AssetPicker>(*m_assetCatalog, m_thumbnails.get());
    m_inspector->SetAssetPicker(m_assetPicker.get());
    // The browser is made below.
    m_assetPicker->SetBrowser({.m_selected =
                                   [this] {
                                       return m_assetBrowser ? m_assetBrowser->GetPrimarySelection()
                                                             : std::string_view{};
                                   },
                               .m_reveal =
                                   [this](const std::string& path) {
                                       if (m_assetBrowser)
                                       {
                                           m_assetBrowser->Select({path});
                                           m_shell->GetPanels().Focus("assets");
                                       }
                                   }});

    const auto open = [this](const std::filesystem::path& file) { m_scene->Open(file); };
    m_openDialog = std::make_unique<editor::SceneOpenDialog>(*m_assetCatalog, m_shell->GetDialogs(), open);
    m_documentCommands->SetOpenPicker([this] { m_openDialog->Show(); });
    m_assetBrowser = std::make_unique<editor::AssetBrowserPanel>(
        *m_assetCatalog, m_shell->GetDialogs(), m_shell->GetToasts(),
        editor::AssetBrowserActions{
            .m_addToScene =
                [this](const editor::AssetCatalogEntry& entry) {
                    const editor::EditorCamera& camera = m_viewport->GetCamera();
                    AddToScene(entry.m_id,
                               camera.GetPosition() + camera.GetForward() * double{CVarDropDistance.Get()});
                },
            .m_openScene =
                [this, open](const editor::AssetCatalogEntry& entry) {
                    m_documentCommands->ConfirmChanges([open, file = entry.m_file] { open(file); });
                },
            .m_openAsset = [this](const editor::AssetCatalogEntry& entry) {
                static_cast<void>(m_documents->Open(entry));
            },
            .m_canOpenAsset = [this](core::AssetType type) { return m_documents && m_documents->CanOpen(type); },
            .m_import = m_cook ? std::function<void()>([this] {
                m_pendingDialog = [this] { ImportWithDialog(false); };
            })
                               : std::function<void()>(),
            .m_changeFiles =
                [this](std::vector<editor::AssetPathChange> changes, std::function<bool()> apply) {
                    ChangeFiles(std::move(changes), std::move(apply));
                },
            .m_otherUsers = [this](std::span<const core::AssetId> assets) { return FindOpenUsers(assets); },
            .m_trashDirectory = m_project->GetLayout().GetEditorCookDirectory() / "Trash"},
        m_thumbnails.get());
    m_viewport->SetDropHandler([this] { DropOnViewport(); });

    m_assetInspector = std::make_unique<editor::AssetInspector>(*m_assetCatalog, *m_assetBrowser, *m_inspectors,
                                                                m_shell->GetToasts());
    m_assetInspector->SetLayer(m_options.assetLayer);
    m_inspector->SetAssetInspector(m_assetInspector.get());
    if (m_cook)
    {
        m_assetInspector->SetOnApplied([this] { m_cook->Cook(); });
    }
    m_emptyWorld = std::make_unique<engine::World>();
    CreateDocuments();
    AddAssetCommands();
    // While the inspector shows assets, undo in it and in the browser is theirs, not the one of the scene.
    for (const char* const panel : {"inspector", "assets"})
    {
        const auto isActive = [this] { return m_assetInspector->IsActive(); };
        m_shell->GetCommands().Add({.id = std::string("assets.undo.") + panel,
                                    .label = "Undo Asset Setting",
                                    .shortcut = ImGuiMod_Ctrl | ImGuiKey_Z,
                                    .isRepeated = true,
                                    .panel = panel,
                                    .execute = [this] { m_assetInspector->Undo(); },
                                    .isEnabled = isActive});
        m_shell->GetCommands().Add({.id = std::string("assets.redo.") + panel,
                                    .label = "Redo Asset Setting",
                                    .shortcut = ImGuiMod_Ctrl | ImGuiKey_Y,
                                    .isRepeated = true,
                                    .panel = panel,
                                    .execute = [this] { m_assetInspector->Redo(); },
                                    .isEnabled = isActive});
    }
}

void EditorApplication::CreateSettingsPanels()
{
    if (!m_inspectors)
    {
        m_inspectors = std::make_unique<editor::InspectorRegistry>();
        editor::StandardInspectors::Register(*m_inspectors);
    }
    m_projectSettings = std::make_unique<editor::ProjectSettingsPanel>(editor::ProjectSettingsPanelDesc{
        .project = *m_project,
        .cvars = m_registry,
        .registry = *m_inspectors,
        .dialogs = m_shell->GetDialogs(),
        .toasts = m_shell->GetToasts(),
        .catalog = m_assetCatalog.get(),
        .picker = m_assetPicker.get(),
        .caps = &m_host->GetGraphics().GetDevice().GetCaps(),
        .getOpenScene = [this]() -> std::string {
            if (!m_assetCatalog || !m_scene || m_scene->GetFile().empty())
            {
                return {};
            }
            for (const editor::AssetCatalogEntry& entry : m_assetCatalog->GetData().m_entries)
            {
                std::error_code error;
                if (entry.m_type == core::AssetType::Scene && !entry.m_file.empty()
                    && std::filesystem::equivalent(entry.m_file, m_scene->GetFile(), error))
                {
                    return entry.m_cookedPath;
                }
            }
            return {};
        }});
    m_export = MakeExport();
    m_deploy = std::make_unique<editor::DeployPanel>(editor::DeployPanelDesc{
        .project = *m_project,
        .registry = *m_inspectors,
        .workers = m_host->GetWorkers(),
        .dialogs = m_shell->GetDialogs(),
        .toasts = m_shell->GetToasts(),
        .editorPlatform = REALITY_EDITOR_PLATFORM,
        .canCook = m_cook != nullptr, // Only with AssetCooker next to the editor.
        .onApplied =
            [this] {
                if (m_cook)
                {
                    m_cook->SetProfile(m_project->GetUserState().m_cookProfile);
                    m_cook->Cook();
                }
                if (m_assetInspector)
                {
                    m_assetInspector->ReloadPolicy();
                }
            },
        .gameExport = m_export.get(),
        .isCooking = [this] { return m_cook && m_cook->IsBusy(); },
        .onExport =
            [this](const std::string& profile, const std::filesystem::path& output) { RequestExport(profile, output); },
        .onExportTo = [this](const std::string& profile) { ChooseExportFolder(profile); },
        .onCancelExport =
            [this] {
                if (m_export)
                {
                    m_export->Cancel();
                }
            },
        .onRunGame =
            [this](const std::filesystem::path& executable) {
                const std::string reason = core::PlatformProcess::StartDetached(executable, {});
                if (!reason.empty())
                {
                    m_shell->GetToasts().Show(editorui::MessageSeverity::Error, "The game cannot be run", reason);
                }
            }});
    for (const char* const panel : {"project", "deploy"})
    {
        const auto settings = [this, panel]() -> editor::ISettingsEditor& {
            if (std::string_view(panel) == "project")
            {
                return *m_projectSettings;
            }
            return *m_deploy;
        };
        m_shell->GetCommands().Add({.id = std::string("settings.undo.") + panel,
                                    .label = "Undo Setting",
                                    .shortcut = ImGuiMod_Ctrl | ImGuiKey_Z,
                                    .isRepeated = true,
                                    .panel = panel,
                                    .execute = [settings] { settings().Undo(); }});
        m_shell->GetCommands().Add({.id = std::string("settings.redo.") + panel,
                                    .label = "Redo Setting",
                                    .shortcut = ImGuiMod_Ctrl | ImGuiKey_Y,
                                    .isRepeated = true,
                                    .panel = panel,
                                    .execute = [settings] { settings().Redo(); }});
    }
}

void EditorApplication::SelectAssetsFromOptions()
{
    if (m_hasSelectedAssets || m_options.selectAsset.empty() || m_assetCatalog->GetGeneration() == 0)
    {
        return;
    }
    m_hasSelectedAssets = true;
    std::vector<std::string> paths;
    std::string_view rest = m_options.selectAsset;
    while (!rest.empty())
    {
        const std::size_t comma = rest.find(',');
        paths.emplace_back(rest.substr(0, comma));
        rest.remove_prefix(comma == std::string_view::npos ? rest.size() : comma + 1);
    }
    m_assetBrowser->Select(std::move(paths));
}

void EditorApplication::AddToScene(core::AssetId mesh, const glm::dvec3& position)
{
    const editor::AssetCatalogEntry* const entry = m_assetCatalog->Find(mesh);
    if (entry != nullptr)
    {
        static_cast<void>(editor::SceneOperations(*m_editState).CreateMesh(mesh, entry->m_name, position));
    }
}

void EditorApplication::DropOnViewport()
{
    const editor::AssetDragPayload* const dragged = editor::AssetDrag::Get();
    if (dragged == nullptr)
    {
        return;
    }
    const editor::AssetDragPayload asset = *dragged;
    const editor::AssetCatalogEntry* const entry = m_assetCatalog->Find(asset.m_id);
    const bool isMaterial = asset.m_type == core::AssetType::Material;
    if ((asset.m_type != core::AssetType::Mesh && !isMaterial) || !m_materialDrop)
    {
        editor::AssetDrag::Reject(asset.m_type == core::AssetType::Scene ? "double click a scene to open it"
                                                                         : "only meshes and materials go in the scene",
                                  true);
        return;
    }
    if (entry != nullptr && !entry->m_isCooked)
    {
        editor::AssetDrag::Reject("it is not cooked yet", true);
        return;
    }
    const editor::ViewportProjection projection(m_viewport->GetCamera(), m_viewport->GetContentPosition(),
                                                m_viewport->GetContentSize());
    const editor::ViewportRay ray = projection.GetRay(ImGui::GetMousePos());
    if (isMaterial)
    {
        if (DrawMaterialTarget(projection, ray))
        {
            m_materialDrop->Drop(asset.m_id, ray);
        }
        return;
    }
    // On the ground under the mouse; without ground there, in front of the camera.
    const double distance = CVarDropDistance.Get();
    double along = ray.m_direction.y < -1e-3 ? -ray.m_origin.y / ray.m_direction.y : distance;
    if (along <= 0.0 || along > distance * 20.0)
    {
        along = distance;
    }
    const glm::dvec3 position = ray.m_origin + ray.m_direction * along;
    DrawPlacement(projection, position);
    if (editor::AssetDrag::Accept("Place in the scene", true))
    {
        AddToScene(asset.m_id, position);
    }
}

bool EditorApplication::DrawMaterialTarget(const editor::ViewportProjection& projection, const editor::ViewportRay& ray)
{
    const std::optional<editor::PickHit> hit = m_materialDrop->Find(ray);
    if (!hit)
    {
        return editor::AssetDrag::Accept("Reading the mesh under the cursor...", true);
    }
    const engine::SceneContext context = m_scene->GetContext();
    const engine::Entity entity = context.ids.Find(hit->m_entity);
    const engine::MeshComponent* const mesh = entity == engine::kNullEntity
        ? nullptr
        : context.world.GetRegistry().try_get<engine::MeshComponent>(entity);
    const engine::RenderMeshInfo* const info = mesh != nullptr ? m_scene->FindMesh(mesh->m_mesh) : nullptr;
    if (info == nullptr)
    {
        editor::AssetDrag::Reject("drop it on a mesh", true);
        return false;
    }
    // The box of the mesh that gets it.
    const core::WorldTransform transform = context.world.GetTransforms().GetWorld(entity);
    std::array<std::optional<ImVec2>, 8> corners{};
    for (std::size_t i = 0; i < corners.size(); ++i)
    {
        const glm::vec3& low = info->bounds.GetMin();
        const glm::vec3& high = info->bounds.GetMax();
        const glm::dvec3 local((i & 1) != 0 ? high.x : low.x, (i & 2) != 0 ? high.y : low.y,
                               (i & 4) != 0 ? high.z : low.z);
        corners[i] = projection.ToScreen(transform.m_position + transform.m_rotation * (local * transform.m_scale));
    }
    ImDrawList& drawList = *ImGui::GetForegroundDrawList();
    const ImU32 color = ImGui::GetColorU32(editorui::EditorTheme::Get().GetPalette().accentHovered);
    for (std::size_t i = 0; i < corners.size(); ++i)
    {
        for (const std::size_t bit : {1u, 2u, 4u})
        {
            const std::size_t other = i | bit;
            if (other != i && corners[i] && corners[other])
            {
                drawList.AddLine(*corners[i], *corners[other], color, 2.0f);
            }
        }
    }
    char hint[128];
    const std::uint32_t slot = hit->m_materialSlot;
    const std::string name = editor::EntityAppearance::GetName(context.world, entity);
    if (slot < info->slotNames.size() && !info->slotNames[slot].empty())
    {
        std::snprintf(hint, sizeof(hint), "Apply to %s, slot %s", name.c_str(), info->slotNames[slot].c_str());
    }
    else
    {
        std::snprintf(hint, sizeof(hint), "Apply to %s, slot %u", name.c_str(), slot);
    }
    return editor::AssetDrag::Accept(hint, true);
}

void EditorApplication::DrawPlacement(const editor::ViewportProjection& projection, const glm::dvec3& position)
{
    constexpr int kSegments = 32;
    constexpr double kRadius = 0.5; // Meters.
    ImDrawList& drawList = *ImGui::GetForegroundDrawList();
    const ImU32 color = ImGui::GetColorU32(editorui::EditorTheme::Get().GetPalette().accentHovered);
    std::optional<ImVec2> previous;
    for (int i = 0; i <= kSegments; ++i)
    {
        const double angle = 6.283185307179586 * i / kSegments;
        const std::optional<ImVec2> next =
            projection.ToScreen(position + glm::dvec3(std::cos(angle), 0.0, std::sin(angle)) * kRadius);
        if (previous && next)
        {
            drawList.AddLine(*previous, *next, color, 2.0f);
        }
        previous = next;
    }
    const std::optional<ImVec2> center = projection.ToScreen(position);
    const std::optional<ImVec2> top = projection.ToScreen(position + glm::dvec3(0.0, kRadius, 0.0));
    if (center && top)
    {
        drawList.AddLine(*center, *top, color, 2.0f);
        drawList.AddCircleFilled(*center, 3.0f, color);
    }
}

// One click every kClickFrames of the ones that are drawn before the screenshot.
void EditorApplication::ClickFromOptions()
{
    constexpr std::uint32_t kFirstFrame = 20;
    constexpr std::uint32_t kClickFrames = 12;
    if (m_readyFrames < kFirstFrame)
    {
        return;
    }
    const std::uint32_t index = (m_readyFrames - kFirstFrame) / kClickFrames;
    if (index >= m_options.clicks.size())
    {
        return;
    }
    const editor::EditorOptions::Click& click = m_options.clicks[index];
    const std::uint32_t step = (m_readyFrames - kFirstFrame) % kClickFrames;
    const int button = click.isRight ? ImGuiMouseButton_Right : ImGuiMouseButton_Left;
    ImGuiIO& io = ImGui::GetIO();
    io.AddMousePosEvent(static_cast<float>(click.position.x), static_cast<float>(click.position.y));
    if (click.isDown || click.isUp)
    {
        if (step == (click.isDown ? 2u : 6u))
        {
            io.AddMouseButtonEvent(button, click.isDown);
        }
    }
    else if (step == 2 || (click.isDouble && step == 4))
    {
        io.AddMouseButtonEvent(button, true);
    }
    else if (step == 3 || (click.isDouble && step == 5))
    {
        io.AddMouseButtonEvent(button, false);
    }
}

void EditorApplication::DragFromOptions()
{
    if (m_options.drag.empty() || !m_assetCatalog)
    {
        return;
    }
    for (const editor::AssetCatalogEntry& entry : m_assetCatalog->GetData().m_entries)
    {
        if (entry.m_path == m_options.drag && ImGui::BeginDragDropSource(ImGuiDragDropFlags_SourceExtern))
        {
            const editor::AssetDragPayload payload{entry.m_id, entry.m_type};
            ImGui::SetDragDropPayload(editor::AssetDragPayload::kName, &payload, sizeof(payload));
            ImGui::EndDragDropSource();
        }
    }
}

void EditorApplication::SelectFromOptions()
{
    const engine::SceneContext context = m_scene->GetContext();
    std::vector<engine::SceneEntityId> selected;
    std::string_view names = m_options.select;
    while (!names.empty())
    {
        const std::size_t comma = names.find(',');
        const std::string_view name = names.substr(0, comma);
        names.remove_prefix(comma == std::string_view::npos ? names.size() : comma + 1);
        for (const engine::Entity entity : context.world.GetRegistry().view<engine::Entity>())
        {
            if (editor::EntityAppearance::GetName(context.world, entity) == name)
            {
                selected.push_back(context.ids.GetOrCreate(entity));
                break;
            }
        }
    }
    m_editState->GetSelection().Set(selected);
}

void EditorApplication::AddCommands()
{
    editorui::CommandRegistry& commands = m_shell->GetCommands();
    const auto hasScene = [this] { return m_scene != nullptr; };
    commands.Add({.id = "view.reset",
                  .label = "Reset Camera",
                  .icon = editorui::Icon::Focus,
                  .shortcut = ImGuiKey_Home,
                  .execute = [this] { static_cast<void>(m_scene->GetStartPose(m_viewport->GetCamera())); },
                  .isEnabled = hasScene});
    editor::EditorMenus::Add(*m_shell);
}

void EditorApplication::AddPanels()
{
    editorui::PanelHost& panels = m_shell->GetPanels();
    const auto add = [&panels](const char* id, const char* title, editorui::Icon icon, editorui::PanelRegion region,
                               int order, std::function<void()> draw) {
        panels.AddPanel({.id = id,
                         .title = title,
                         .icon = icon,
                         .region = region,
                         .order = order,
                         .draw = std::move(draw)});
    };
    const auto placeholder = [](const char* text) {
        return [text] { editor::PlaceholderPanel::Draw(text); };
    };
    using editorui::Icon;
    using editorui::PanelRegion;
    add("scene.explorer", "Scene Explorer", Icon::Hierarchy, PanelRegion::RightTop, 0, [this] {
        if (!m_hierarchy)
        {
            editor::PlaceholderPanel::Draw("No scene");
            return;
        }
        m_hierarchy->Draw(m_scene->GetName() + (m_scene->GetFile().empty() ? "" : ".rscene"));
    });
    add("inspector", "Inspector", Icon::Inspector, PanelRegion::RightBottom, 0, [this] {
        m_inspector ? m_inspector->Draw() : editor::PlaceholderPanel::Draw("No scene");
    });
    add("environment", "Environment", Icon::Environment, PanelRegion::RightBottom, 10,
        placeholder("The sky and its light are the Environment component: select the entity that has it and edit it "
                    "in the Inspector."));
    add("project", "Project", Icon::Project, PanelRegion::RightBottom, 20, [this] { m_projectSettings->Draw(); });
    add("deploy", "Deploy", Icon::Package, PanelRegion::RightBottom, 30, [this] { m_deploy->Draw(); });
    add("assets", "Assets", Icon::Folder, PanelRegion::Bottom, 0, [this] {
        m_assetBrowser ? m_assetBrowser->Draw() : editor::PlaceholderPanel::Draw("No assets");
    });
    add("console", "Console", Icon::Console, PanelRegion::Bottom, 10, [this] { m_console->Draw(); });
    add("cvars", "CVars", Icon::Sliders, PanelRegion::Bottom, 20, [this] { m_cvarPanel->Draw(); });
    panels.AddPanel({.id = "profiler",
                     .title = "Profiler",
                     .icon = Icon::Clock,
                     .region = PanelRegion::Bottom,
                     .order = 30,
                     .isVisible = false,
                     .draw = [this] {
                         m_isProfilerDrawn = true;
                         m_profiler->Draw();
                     }});
}

void EditorApplication::AddStatusItems()
{
    editorui::StatusBar& status = m_shell->GetStatusBar();
    status.AddLeft([this] {
        ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(ImGui::GetStyle().FramePadding.x, 0.0f));
        if (editorui::Button("Content"))
        {
            m_shell->GetPanels().Focus("assets");
        }
        ImGui::SameLine();
        if (editorui::Button("Console"))
        {
            m_shell->GetPanels().Focus("console");
            m_console->FocusInput();
        }
        ImGui::PopStyleVar();
    });
    status.AddLeft([this] {
        const ImVec4 color = editorui::EditorTheme::Get().GetPalette().accent;
        editorui::IconItem(editorui::Icon::Sliders, ImGui::GetTextLineHeight(), color);
        ImGui::SameLine();
        ImGui::TextColored(color, "%s",
                           !m_scene                                                      ? "No assets"
                           : m_scene->GetStatus() == editor::SceneSessionStatus::Opening ? "Loading"
                                                                                         : "Editing");
        ImGui::SameLine();
        ImGui::TextDisabled("%s / %s", m_projectName.c_str(), m_scene ? m_scene->GetName().c_str() : "No Scene");
    });
    status.AddRight([this] {
        ImGui::TextDisabled("%.0f FPS  |  %zu entities  |  %.2f ms",
                            m_frameSeconds > 0.0f ? static_cast<double>(1.0f / m_frameSeconds) : 0.0,
                            m_scene ? m_scene->GetEntityCount() : 0, static_cast<double>(m_frameSeconds * 1000.0f));
    });
    status.AddRight([this] {
        const bool isModified = m_document && m_document->IsModified();
        ImGui::TextDisabled(isModified ? "Unsaved changes" : "All saved");
    });
}

void EditorApplication::AddBranding()
{
    editorui::CommandRegistry& commands = m_shell->GetCommands();
    commands.Add({.id = "help.about", .label = "About Reality Studio", .execute = [this] {
                      m_shell->GetDialogs().ShowCustom("About Reality Studio", [this] {
                          const auto centered = [](const char* text, bool isMuted = false) {
                              const float space = ImGui::GetContentRegionAvail().x - ImGui::CalcTextSize(text).x;
                              ImGui::SetCursorPosX(ImGui::GetCursorPosX() + std::max(space * 0.5f, 0.0f));
                              isMuted ? ImGui::TextDisabled("%s", text) : ImGui::TextUnformatted(text);
                          };
                          if (m_branding && m_branding->GetLogoVertical().id != 0)
                          {
                              const BrandingAssets::Image& logo = m_branding->GetLogoVertical();
                              const float height = 150.0f * m_theme->GetScale();
                              const float space = ImGui::GetContentRegionAvail().x - height * logo.aspect;
                              ImGui::SetCursorPosX(ImGui::GetCursorPosX() + std::max(space * 0.5f, 0.0f));
                              ImGui::Image(logo.id, ImVec2(height * logo.aspect, height));
                          }
                          {
                              const editorui::FontScope font(editorui::FontRole::Strong);
                              centered("Reality Studio");
                          }
                          centered("Reality Engine " REALITY_EDITOR_VERSION);
                          ImGui::Spacing();
                          centered("Vulkan renderer, Jolt physics, C# scripting", true);
                          centered("and a data-driven editor UI.", true);
                          centered("Windows, Linux and macOS.", true);
                          ImGui::Spacing();
                          centered("Copyright \xC2\xA9 2026 Brayan Rivas");
                      });
                  }});
    if (!m_branding || m_branding->GetLogoHorizontal().id == 0)
    {
        return; // The menu bar writes the name instead.
    }
    m_shell->GetMenuBar().SetBrand([this](float height) {
        const BrandingAssets::Image& logo = m_branding->GetLogoHorizontal();
        const float width = height * logo.aspect;
        const float x = ImGui::GetCursorScreenPos().x;
        const float y = ImGui::GetWindowPos().y + (ImGui::GetWindowHeight() - height) * 0.5f;
        ImDrawList& drawList = *ImGui::GetWindowDrawList();
        drawList.AddImage(logo.id, ImVec2(x, y), ImVec2(x + width, y + height));
        const float separator = x + width + ImGui::GetStyle().ItemSpacing.x * 2.0f;
        drawList.AddLine(ImVec2(separator, y), ImVec2(separator, y + height), ImGui::GetColorU32(ImGuiCol_Separator));
        ImGui::Dummy(ImVec2(width + ImGui::GetStyle().ItemSpacing.x * 2.0f, ImGui::GetFrameHeight()));
    });
}

EditorExitCode EditorApplication::RunLoop()
{
    const engine::ApplicationStatus status = m_host->Run(*this);
    if (status != engine::ApplicationStatus::Success)
    {
        m_exitCode = EditorExitCode::Failure;
    }
    if (m_project != nullptr)
    {
        static_cast<void>(m_project->SaveTagsAndLayers());
        if (const core::ICVar* const width = m_registry.Find("sys.Editor.Documents.DetailsWidth");
            width != nullptr && m_documents)
        {
            m_project->GetUserState().m_documentDetailsWidth = std::get<std::int32_t>(width->GetValue());
        }
        static_cast<void>(m_project->SaveUserState());
    }
    if (!m_options.screenshot.empty() && m_screenshot->GetStatus() != WindowScreenshot::Status::Written)
    {
        REALITY_LOG(LogEditorApp, Error, "The screenshot was not saved");
        m_exitCode = EditorExitCode::Failure;
    }
    return m_exitCode;
}

bool EditorApplication::Update(const engine::ApplicationFrame& frame, engine::FrameProxy& proxy)
{
    const WindowScreenshot::Status screenshot = m_screenshot->GetStatus();
    if (m_shell->IsQuitRequested() || screenshot == WindowScreenshot::Status::Written
        || screenshot == WindowScreenshot::Status::Failed)
    {
        return false;
    }
    rhi::Window& window = m_host->GetGraphics().GetWindow();
    // A dialog of the system is modal: opened here, outside of the frame of Dear ImGui.
    if (const auto dialog = std::exchange(m_pendingDialog, nullptr))
    {
        dialog();
    }
    if (m_hub)
    {
        m_hub->ShowPendingDialog();
    }
    if (m_isEditorPending)
    {
        CreateEditor();
    }
    for (const rhi::WindowEvent& event : frame.m_events)
    {
        if (event.window == window.GetId() && event.type == rhi::WindowEventType::CloseRequested)
        {
            m_shell->RequestQuit();
        }
        else if (event.window == window.GetId() && event.type == rhi::WindowEventType::FilesDropped)
        {
            std::vector<std::filesystem::path> files = window.TakeDroppedFiles();
            if (m_assetBrowser)
            {
                Import(std::move(files));
            }
        }
    }
    m_input->Update();

    const float elapsed = frame.m_elapsedSeconds;
    const float seconds = std::min(elapsed, kMaxTimeStep);
    m_frameSeconds += (elapsed - m_frameSeconds) * (m_frameSeconds == 0.0f ? 1.0f : kSmoothing);

    if (m_options.dragAt)
    {
        ImGui::GetIO().AddMousePosEvent(static_cast<float>(m_options.dragAt->x), static_cast<float>(m_options.dragAt->y));
        ImGui::GetIO().AddMouseButtonEvent(ImGuiMouseButton_Left, true);
    }
    ClickFromOptions();
    m_imgui->BeginFrame({window.GetSize(), window.GetFramebufferSize(), elapsed, window.GetContentScale()});
    m_registry.DispatchChanges();
    m_console->Update();
    if (m_thumbnails)
    {
        m_thumbnails->Update(); // Before anything asks for one.
    }
    if (m_hub || m_isPreparing || m_isEditorPending)
    {
        // Only Dear ImGui: there is no scene yet.
        if (m_hub)
        {
            UpdateHub();
        }
        else
        {
            m_splash->Draw(m_branding.get(), m_projectName.c_str(), "Cooking the assets");
            if (m_isPreparing)
            {
                UpdatePreparing();
            }
        }
        proxy.m_sceneExtent = {};
        proxy.m_sceneImage = renderer::ImGuiTextureId::Invalid;
        proxy.m_tag = IsScreenshotFrame() ? kScreenshotTag : 0;
        proxy.m_scene.Clear();
        proxy.m_texturePreview.reset();
        proxy.m_offscreen.Clear();
        if (m_branding)
        {
            m_branding->Update(proxy.m_scene.assets);
        }
        m_imgui->EndFrame(proxy.m_imgui);
        return true;
    }
    if (m_editState)
    {
        m_editState->BeginFrame();
    }
    m_drawnDocument = nullptr;
    m_profiler->Update(frame, std::exchange(m_isProfilerDrawn, false)); // Before the shell draws the panels.
    m_shell->BeginFrame();
    DragFromOptions();

    if (m_assetCatalog)
    {
        m_assetCatalog->Update();
        UpdateFileChange();
        UpdateImport();
        UpdateExport();
        UpdateProjectScene();
        SaveSceneFromOptions();
    }
    if (m_documents)
    {
        UpdateDocuments();
    }
    if (m_assetInspector)
    {
        SelectAssetsFromOptions();
        RunAssetAction();
        m_assetInspector->Update(m_editState->GetSelection());
    }
    UpdateScene();
    const bool isOpening = m_scene && m_scene->GetStatus() == editor::SceneSessionStatus::Opening;
    const bool isDocumentShown = m_documents && m_documents->GetActive() != nullptr;
    if (isDocumentShown)
    {
        m_viewport->Suspend();
        DrawDocumentTabs();
        DrawDocument(seconds);
    }
    else
    {
        char title[128];
        std::snprintf(title, sizeof(title), "Scene - %s", m_scene ? m_scene->GetName().c_str() : "No Scene");
        m_viewport->Draw(m_shell->GetPanels(),
                         {.title = title,
                          .isModified = m_document && m_document->IsModified(),
                          .message = !m_scene ? std::string_view("No cooked assets: there is no scene to show")
                              : isOpening     ? std::string_view("Loading...")
                                              : std::string_view(),
                          .seconds = seconds,
                          .frameSeconds = m_frameSeconds,
                          .entityCount = m_scene ? m_scene->GetEntityCount() : 0,
                          .selectionCount = m_editState ? m_editState->GetSelection().GetCount() : 0,
                          .stats = &frame.m_stats,
                          .isInputBlocked = m_splash->IsActive() || m_shell->GetDialogs().GetPendingCount() > 0,
                              .topInset = m_documents ? editor::AssetDocumentHost::kTabHeight * m_theme->GetScale()
                                                      : 0.0f});
        if (m_documents)
        {
            DrawDocumentTabs();
        }
    }
    // The splash also covers the loading of what the scene draws, so that it is not shown half empty.
    m_splash->Update(elapsed,
                     !isOpening && m_pendingScene.empty() && (!m_scene || m_scene->GetPendingAssets() == 0));
    if (m_splash->IsActive())
    {
        m_splash->Draw(m_branding.get(), m_projectName.c_str());
    }
    // While the splash covers the editor, no shortcut acts.
    // A tool that is in use has the keys, such as Escape; merely hovering an icon does not.
    const bool isToolDragging = m_viewport->IsToolUsingMouse() && ImGui::IsMouseDown(ImGuiMouseButton_Left);
    // Where the toasts and the progress are: over the scene, or over the central area.
    const editorui::PanelHost& panels = m_shell->GetPanels();
    const ImVec2 origin = isDocumentShown ? panels.GetCentralPosition() : m_viewport->GetContentPosition();
    const ImVec2 size = isDocumentShown ? panels.GetCentralSize() : m_viewport->GetContentSize();
    m_shell->EndFrame({.toastOrigin = origin,
                       .isNavigating = m_splash->IsActive() || m_viewport->IsNavigating() || isToolDragging,
                       .isViewportFocused = m_viewport->IsFocused(),
                       .isDocumentActive = m_documents && m_documents->GetActive() != nullptr});
    if (m_cook)
    {
        editor::CookProgressOverlay::Draw(m_cook->GetProgress(), origin, size);
    }
    if (m_export)
    {
        editor::CookProgressOverlay::Draw(m_export->GetProgress(), origin, size);
    }
    if (m_assetCatalog)
    {
        editor::AssetDrag::DrawPreview(*m_assetCatalog, m_thumbnails.get());
    }
    if (m_recovery)
    {
        m_recovery->Update(static_cast<double>(elapsed));
    }
    if (m_editState)
    {
        // What the shell changed, such as with a dialog or a shortcut, is in this frame.
        m_editState->EndFrame();
    }
    for (editor::ISettingsEditor* const settings : {static_cast<editor::ISettingsEditor*>(m_projectSettings.get()),
                                                    static_cast<editor::ISettingsEditor*>(m_deploy.get()),
                                                    static_cast<editor::ISettingsEditor*>(m_assetInspector.get())})
    {
        if (settings != nullptr)
        {
            settings->EndFrame();
        }
    }
    m_projectName = m_project->GetDescriptor().m_name; // The panel Project may have changed it.

    proxy.m_tag = IsScreenshotFrame() ? kScreenshotTag : 0;
    proxy.m_texturePreview.reset();
    if (m_scene)
    {
        m_scene->Update();
        UpdateScene();
        if (m_materialDrop)
        {
            m_materialDrop->Update();
        }
    }
    if (m_drawnDocument != nullptr)
    {
        ExtractDocument(proxy);
    }
    else
    {
        proxy.m_sceneExtent = m_viewport->GetExtent();
        proxy.m_sceneImage = m_viewport->GetImage();
        if (m_scene)
        {
            m_scene->Extract(m_viewport->GetCamera(), proxy.m_sceneExtent, proxy.m_scene);
        }
        else
        {
            proxy.m_scene.Clear();
        }
    }
    // Last: the preview that was extracted is of them.
    if (m_documents)
    {
        m_documents->EndFrame();
        m_drawnDocument = nullptr;
    }
    ExtractThumbnail(proxy);
    if (m_branding)
    {
        m_branding->Update(proxy.m_scene.assets);
    }
    m_imgui->EndFrame(proxy.m_imgui);
    if (m_layoutFile)
    {
        m_layoutFile->Update();
    }
    return true;
}

void EditorApplication::UpdateScene()
{
    if (!m_scene)
    {
        return;
    }
    if (m_scene->GetStatus() == editor::SceneSessionStatus::Failed)
    {
        if (m_options.screenshot.empty())
        {
            m_shell->GetDialogs().ShowMessage("Open Scene", m_scene->GetError(), editorui::MessageSeverity::Error);
        }
        else
        {
            m_exitCode = EditorExitCode::Failure;
        }
        m_scene->ClearError();
    }
    editor::EditorCamera& camera = m_viewport->GetCamera();
    // In every frame: what the inspector changes of the camera is seen at once, as the game would.
    camera.SetOptics(m_scene->GetViewOptics());
    if (m_scene->GetGeneration() != m_sceneGeneration)
    {
        m_sceneGeneration = m_scene->GetGeneration();
        if (m_documents)
        {
            m_documents->ShowScene(); // Another scene: it is what the user asked for.
        }
        static_cast<void>(m_scene->GetStartPose(camera));
        if (m_options.camera)
        {
            camera.SetPose(m_options.camera->position, m_options.camera->yaw, m_options.camera->pitch);
        }
        if (m_editState && !m_options.select.empty()
            && m_scene->GetStatus() == editor::SceneSessionStatus::Ready)
        {
            // The state takes the new scene before the selection, so that it does not clear it.
            m_editState->BeginFrame();
            SelectFromOptions();
            editor::SelectionMarks::Apply(*m_scene, m_editState->GetSelection());
        }
    }
}

void EditorApplication::ExtractThumbnail(engine::FrameProxy& proxy)
{
    if (!m_thumbnails)
    {
        proxy.m_offscreen.Clear();
        return;
    }
    // While the catalog scans, what it says of the cooked files may not be what is loaded.
    bool canDraw = !m_assetCatalog->IsScanning();
    for (const auto& document : m_documents->GetDocuments())
    {
        canDraw = canDraw && !document->HasDrafts();
    }
    m_thumbnails->Extract(*m_scene, canDraw, proxy.m_offscreen);
}

bool EditorApplication::IsScreenshotFrame()
{
    if (m_options.screenshot.empty() || m_screenshot->GetStatus() != WindowScreenshot::Status::None
        || m_isPreparing || m_isEditorPending || !m_pendingScene.empty() || (m_assetCatalog && m_assetCatalog->IsScanning()) || IsImporting()
        || (m_thumbnails && m_thumbnails->IsBusy())
        || (!m_options.isSplashScreenshot && m_scene && m_scene->GetStatus() == editor::SceneSessionStatus::Opening)
        || (m_documents && !m_options.openAsset.empty() && !m_hasOpenedAssets))
    {
        return false;
    }
    // Once: the proxy of the next frames must not ask for it again.
    return ++m_readyFrames == m_options.screenshotFrames;
}

} // namespace reality::editorapp
