#include "EditorApplication.h"

#include "BrandingAssets.h"
#include "EditorFrameRenderer.h"
#include "EditorGraphics.h"
#include "EditorLog.h"
#include "EditorPaths.h"
#include "EditorRenderer.h"
#include "SplashScreen.h"
#include "WindowScreenshot.h"

#include <RealityCore/CVar/CVar.h>
#include <RealityCore/Input/InputSystem.h>
#include <RealityCore/Log/Log.h>
#include <RealityCore/Platform/FileSystem.h>
#include <RealityCore/Threading/ThreadPool.h>
#include <RealityEditor/Application/EditorLayoutFile.h>
#include <RealityEditor/Assets/AssetBrowserPanel.h>
#include <RealityEditor/Assets/AssetCatalog.h>
#include <RealityEditor/Assets/AssetDragPayload.h>
#include <RealityEditor/Assets/AssetInspector.h>
#include <RealityEditor/Assets/AssetPicker.h>
#include <RealityEditor/Assets/SceneOpenDialog.h>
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
#include <RealityEditor/Viewport/SceneIconTool.h>
#include <RealityEditor/Viewport/SelectionTool.h>
#include <RealityEngine/Scene/World.h>
#include <RealityEngine/Serialization/SceneContext.h>
#include <RealityEngine/Serialization/SceneEntityIds.h>
#include <RealityEditor/Project/ProjectHub.h>
#include <RealityEditor/Console/CVarPanel.h>
#include <RealityEditor/Console/ConsolePanel.h>
#include <RealityEditor/Panels/PlaceholderPanel.h>
#include <RealityEditor/Scene/SceneSession.h>
#include <RealityEditor/Selection/SelectionMarks.h>
#include <RealityEditor/UI/EditorImGuiCustomization.h>
#include <RealityEditor/Viewport/SceneViewport.h>
#include <RealityEditorUI/Theme/EditorTheme.h>
#include <RealityEditorUI/Icons/IconDrawing.h>
#include <RealityEditorUI/Theme/FontScope.h>
#include <RealityEditorUI/Widgets/Button.h>
#include <RealityEngine/ImGui/ImGuiFrameDesc.h>
#include <RealityEngine/ImGui/ImGuiSession.h>
#include <RealityEngine/ImGui/ImGuiSessionDesc.h>
#include <RealityRHI/Device/Device.h>
#include <RealityRHI/Device/PipelineCacheFile.h>
#include <RealityRHI/Platform/Window.h>
#include <RealityRHI/Platform/WindowSystem.h>
#include <RealityRHI/Swapchain/Swapchain.h>
#include <RealityRenderCore/RenderThread/RenderThread.h>

#include <imgui.h>

#include <algorithm>
#include <cstdio>
#include <functional>
#include <string>
#include <thread>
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
    EditorExitCode failure = EditorExitCode::Failure;
    m_graphics = EditorGraphics::Create(m_counters, failure);
    if (!m_graphics)
    {
        return failure;
    }
    rhi::Device& device = m_graphics->GetDevice();
    // Before any pipeline is created.
    if (const std::filesystem::path file = EditorPaths::GetPipelineCache(); !file.empty())
    {
        m_pipelineCache = std::make_unique<rhi::PipelineCacheFile>(device, file);
        m_pipelineCache->Load();
    }
    m_workers = std::make_unique<core::ThreadPool>(core::ThreadPool::GetDefaultWorkerCount());
    m_screenshot = std::make_unique<WindowScreenshot>(device, m_options.screenshot);
    m_renderer = EditorRenderer::Create(device, m_graphics->GetSwapchain().GetFormat(), paths.GetShaderDirectory(),
                                        *m_workers, *m_screenshot);
    if (!m_renderer)
    {
        return EditorExitCode::Failure;
    }
    if (m_pipelineCache)
    {
        m_pipelineCache->Save();
    }
    if (!InitializeInterface(paths))
    {
        return EditorExitCode::Failure;
    }
    // Last: from here on, what submits to the device belongs to its thread.
    m_frameRenderer = std::make_unique<EditorFrameRenderer>(*m_graphics, *m_renderer);
    m_renderThread = std::make_unique<rendercore::RenderThread>();
    return EditorExitCode::Success;
}

bool EditorApplication::InitializeInterface(const EditorPaths& paths)
{
    rhi::WindowSystem& windows = m_graphics->GetWindowSystem();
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
    m_shell = std::make_unique<editor::EditorShell>();
    m_branding = BrandingAssets::Create(paths.GetRoot() / "Branding", *m_workers, m_imgui->GetImages());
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
        m_scene = editor::SceneSession::Create(m_cookedDirectory, *m_workers);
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
    m_recovery = std::make_unique<editor::SceneRecovery>(*m_document, *m_workers, std::move(recovery));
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
    m_assetCatalog = std::make_unique<editor::AssetCatalog>(std::move(desc), *m_workers);
    m_assetPicker = std::make_unique<editor::AssetPicker>(*m_assetCatalog);
    m_inspector->SetAssetPicker(m_assetPicker.get());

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
            .m_import = m_cook ? std::function<void()>([this] {
                m_pendingDialog = [this] { ImportWithDialog(false); };
            })
                               : std::function<void()>()});
    m_viewport->SetDropHandler([this] { DropOnViewport(); });

    m_assetInspector = std::make_unique<editor::AssetInspector>(*m_assetCatalog, *m_assetBrowser, *m_inspectors,
                                                                m_shell->GetToasts());
    m_assetInspector->SetLayer(m_options.assetLayer);
    m_inspector->SetAssetInspector(m_assetInspector.get());
    if (m_cook)
    {
        m_assetInspector->SetOnApplied([this] { m_cook->Cook(); });
    }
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
    m_deploy = std::make_unique<editor::DeployPanel>(editor::DeployPanelDesc{
        .project = *m_project,
        .registry = *m_inspectors,
        .workers = *m_workers,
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
    const ImGuiPayload* const dragged = ImGui::GetDragDropPayload();
    if (dragged == nullptr || !dragged->IsDataType(editor::AssetDragPayload::kName))
    {
        return;
    }
    const auto asset = *static_cast<const editor::AssetDragPayload*>(dragged->Data);
    if (asset.m_type != core::AssetType::Mesh
        || ImGui::AcceptDragDropPayload(editor::AssetDragPayload::kName) == nullptr)
    {
        return;
    }
    // On the ground under the mouse; without ground there, in front of the camera.
    const editor::ViewportProjection projection(m_viewport->GetCamera(), m_viewport->GetContentPosition(),
                                                m_viewport->GetContentSize());
    const editor::ViewportRay ray = projection.GetRay(ImGui::GetMousePos());
    const double distance = CVarDropDistance.Get();
    double along = ray.m_direction.y < -1e-3 ? -ray.m_origin.y / ray.m_direction.y : distance;
    if (along <= 0.0 || along > distance * 20.0)
    {
        along = distance;
    }
    AddToScene(asset.m_id, ray.m_origin + ray.m_direction * along);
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
        placeholder("The settings of the environment are not implemented yet."));
    add("project", "Project", Icon::Project, PanelRegion::RightBottom, 20, [this] { m_projectSettings->Draw(); });
    add("deploy", "Deploy", Icon::Package, PanelRegion::RightBottom, 30, [this] { m_deploy->Draw(); });
    add("assets", "Assets", Icon::Folder, PanelRegion::Bottom, 0, [this] {
        m_assetBrowser ? m_assetBrowser->Draw() : editor::PlaceholderPanel::Draw("No assets");
    });
    add("console", "Console", Icon::Console, PanelRegion::Bottom, 10, [this] { m_console->Draw(); });
    add("cvars", "CVars", Icon::Sliders, PanelRegion::Bottom, 20, [this] { m_cvarPanel->Draw(); });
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
    m_previousFrame = Clock::now();
    std::uint64_t frameCount = 0;
    bool isRunning = true;
    while (isRunning && HandleRenderStatus())
    {
        // Waits for the Render Thread: the input is read after it, for lower latency.
        const rendercore::RenderFrame frame = m_renderThread->BeginFrame();
        UpdateFrame(m_proxies.Write(frame));
        m_renderThread->EndFrame([this, frame] { m_frameRenderer->Render(m_proxies.Read(frame)); });
        if (m_layoutFile)
        {
            m_layoutFile->Update();
        }
        // Once there is something to see in it.
        if (!m_isWindowShown && m_frameRenderer->GetPresentedFrames() > 1)
        {
            m_graphics->GetWindow().Show();
            m_isWindowShown = true;
        }

        ++frameCount;
        const std::int32_t limit = CVarExitAfterFrames.Get();
        const WindowScreenshot::Status screenshot = m_screenshot->GetStatus();
        isRunning = !m_shell->IsQuitRequested()
            && (limit <= 0 || frameCount < static_cast<std::uint64_t>(limit))
            && screenshot != WindowScreenshot::Status::Written && screenshot != WindowScreenshot::Status::Failed;
    }
    m_renderThread->Flush();
    // The last frames may have failed after the last check.
    if (m_frameRenderer->GetStatus() == rhi::SwapchainStatus::DeviceLost)
    {
        m_exitCode = EditorExitCode::Failure;
    }
    m_graphics->GetDevice().WaitIdle();
    // The Render Thread is idle and runs nothing else.
    m_screenshot->Poll();
    if (m_project != nullptr)
    {
        static_cast<void>(m_project->SaveTagsAndLayers());
        static_cast<void>(m_project->SaveUserState());
    }
    if (!m_options.screenshot.empty() && m_screenshot->GetStatus() != WindowScreenshot::Status::Written)
    {
        REALITY_LOG(LogEditorApp, Error, "The screenshot was not saved");
        m_exitCode = EditorExitCode::Failure;
    }
    if (m_pipelineCache)
    {
        m_pipelineCache->Save();
    }
    REALITY_LOG(LogEditorApp, Info, "Closing after {} frames, {} presented", frameCount,
                m_frameRenderer->GetPresentedFrames());
    return m_exitCode;
}

bool EditorApplication::HandleRenderStatus()
{
    switch (m_frameRenderer->GetStatus())
    {
    case rhi::SwapchainStatus::Ready:
        return true;
    case rhi::SwapchainStatus::Unavailable:
        std::this_thread::sleep_for(std::chrono::milliseconds(std::max(CVarIdleSleep.Get(), 0)));
        return true;
    case rhi::SwapchainStatus::SurfaceLost:
        // The swapchain is created and destroyed on the main thread, with the Render Thread idle.
        m_renderThread->Flush();
        m_renderer->ReleaseSwapchainResources();
        if (m_graphics->RecreateSwapchain())
        {
            m_frameRenderer->ResetStatus();
            return true;
        }
        break;
    case rhi::SwapchainStatus::DeviceLost:
        break;
    }
    m_exitCode = EditorExitCode::Failure;
    return false;
}

void EditorApplication::UpdateFrame(EditorProxy& proxy)
{
    rhi::Window& window = m_graphics->GetWindow();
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
    for (const rhi::WindowEvent& event : m_graphics->GetWindowSystem().PollEvents())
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

    const Clock::time_point now = Clock::now();
    const float elapsed = std::chrono::duration<float>(now - m_previousFrame).count();
    const float seconds = std::min(elapsed, kMaxTimeStep);
    m_previousFrame = now;
    m_frameSeconds += (elapsed - m_frameSeconds) * (m_frameSeconds == 0.0f ? 1.0f : kSmoothing);
    m_frameRenderer->GetStats().Read(m_stats);

    m_imgui->BeginFrame({window.GetSize(), window.GetFramebufferSize(), elapsed, window.GetContentScale()});
    m_registry.DispatchChanges();
    m_console->Update();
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
        proxy.framebufferSize = window.GetFramebufferSize();
        proxy.viewportExtent = {};
        proxy.viewportImage = renderer::ImGuiTextureId::Invalid;
        proxy.isCaptured = IsScreenshotFrame();
        proxy.scene.Clear();
        if (m_branding)
        {
            m_branding->Update(proxy.scene.assets);
        }
        m_imgui->EndFrame(proxy.imgui);
        return;
    }
    if (m_editState)
    {
        m_editState->BeginFrame();
    }
    m_shell->BeginFrame();

    if (m_assetCatalog)
    {
        m_assetCatalog->Update();
        UpdateImport();
        UpdateProjectScene();
        SaveSceneFromOptions();
    }
    if (m_assetInspector)
    {
        SelectAssetsFromOptions();
        m_assetInspector->Update(m_editState->GetSelection());
    }
    UpdateScene();
    const bool isOpening = m_scene && m_scene->GetStatus() == editor::SceneSessionStatus::Opening;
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
                      .stats = &m_stats,
                      .isInputBlocked = m_splash->IsActive() || m_shell->GetDialogs().GetPendingCount() > 0});
    m_splash->Update(elapsed, !isOpening && m_pendingScene.empty());
    if (m_splash->IsActive())
    {
        m_splash->Draw(m_branding.get(), m_projectName.c_str());
    }
    // While the splash covers the editor, no shortcut acts.
    // A tool that is in use has the keys, such as Escape; merely hovering an icon does not.
    const bool isToolDragging = m_viewport->IsToolUsingMouse() && ImGui::IsMouseDown(ImGuiMouseButton_Left);
    m_shell->EndFrame({.toastOrigin = m_viewport->GetContentPosition(),
                       .isNavigating = m_splash->IsActive() || m_viewport->IsNavigating() || isToolDragging,
                       .isViewportFocused = m_viewport->IsFocused()});
    if (m_cook)
    {
        editor::CookProgressOverlay::Draw(m_cook->GetProgress(), m_viewport->GetContentPosition(),
                                          m_viewport->GetContentSize());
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
    for (editor::ISettingsEditor* const settings : GetSettingsEditors())
    {
        settings->EndFrame();
    }
    m_projectName = m_project->GetDescriptor().m_name; // The panel Project may have changed it.

    proxy.framebufferSize = window.GetFramebufferSize();
    proxy.viewportExtent = m_viewport->GetExtent();
    proxy.viewportImage = m_viewport->GetImage();
    proxy.isCaptured = IsScreenshotFrame();
    if (m_scene)
    {
        m_scene->Update();
        UpdateScene();
        m_scene->Extract(m_viewport->GetCamera(), proxy.viewportExtent, proxy.scene);
    }
    else
    {
        proxy.scene.Clear();
    }
    if (m_branding)
    {
        m_branding->Update(proxy.scene.assets);
    }
    m_imgui->EndFrame(proxy.imgui);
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

bool EditorApplication::IsScreenshotFrame()
{
    if (m_options.screenshot.empty() || m_screenshot->GetStatus() != WindowScreenshot::Status::None
        || m_isPreparing || m_isEditorPending || !m_pendingScene.empty() || (m_assetCatalog && m_assetCatalog->IsScanning()) || IsImporting()
        || (!m_options.isSplashScreenshot && m_scene && m_scene->GetStatus() == editor::SceneSessionStatus::Opening))
    {
        return false;
    }
    // Once: the proxy of the next frames must not ask for it again.
    return ++m_readyFrames == m_options.screenshotFrames;
}

} // namespace reality::editorapp
