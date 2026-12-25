// The documents of the assets: their tabs, and what takes the place of the scene while one is active.
#include "EditorApplication.h"

#include "EditorLog.h"
#include "SplashScreen.h"

#include <RealityAssetMeta/MaterialGraph/MaterialGraphFile.h>
#include <RealityAssetMeta/MaterialGraph/MaterialNodeLibrary.h>
#include <RealityCore/CVar/CVar.h>
#include <RealityCore/CVar/CVarRegistry.h>
#include <RealityCore/Log/Log.h>
#include <RealityCore/Material/CoreMaterialShaders.h>
#include <RealityCore/Material/MaterialShaderRegistry.h>
#include <RealityEditor/Application/EditorShell.h>
#include <RealityEditor/Assets/AssetBrowserPanel.h>
#include <RealityEditor/Assets/AssetCatalog.h>
#include <RealityEditor/Documents/AssetDocumentContext.h>
#include <RealityEditor/Documents/AssetDocumentHost.h>
#include <RealityEditor/Documents/SceneDocument.h>
#include <RealityEditor/Import/CookQueue.h>
#include <RealityEditor/Material/MaterialEditor.h>
#include <RealityEditor/MaterialGraph/MaterialGraphEditor.h>
#include <RealityEditor/NodeGraph/GraphFragment.h>
#include <RealityEditor/Mesh/MeshEditor.h>
#include <RealityEditor/Preview/PreviewFrame.h>
#include <RealityEditor/Scene/SceneSession.h>
#include <RealityEditor/Texture/TextureEditor.h>
#include <RealityEditor/Viewport/SceneViewport.h>
#include <RealityEditorUI/Panels/PanelHost.h>
#include <RealityEditorUI/Theme/EditorTheme.h>
#include <RealityEngine/Application/FrameProxy.h>
#include <RealityEngine/ImGui/ImGuiSession.h>
#include <RealityEngine/RenderBridge/SceneExtractor.h>
#include <RealityEngine/Scene/World.h>

#include <imgui.h>

#include <cstdio>
#include <string_view>

namespace reality::editorapp
{
namespace
{

core::CVar<std::int32_t> CVarCompileTimeout("sys.Editor.MaterialGraph.CompileTimeout", 120,
                                            "Seconds that compiling the preview of a material graph may take.",
                                            core::CVarFlags::None, {.m_min = 1.0, .m_unit = "s"});

} // namespace

void EditorApplication::CreateDocuments()
{
    // The same as the one of the renderer.
    m_materialShaders = std::make_unique<core::MaterialShaderRegistry>();
    core::CoreMaterialShaders::Register(*m_materialShaders);
    m_materialShaders->Freeze();
    m_materialNodes = std::make_unique<assetmeta::MaterialNodeLibrary>(*m_materialShaders);
    m_documentContext = std::make_unique<editor::AssetDocumentContext>(editor::AssetDocumentContext{
        .m_catalog = *m_assetCatalog,
        .m_picker = *m_assetPicker,
        .m_inspectors = *m_inspectors,
        .m_shaders = *m_materialShaders,
        .m_session = *m_scene,
        .m_images = m_imgui->GetImages(),
        .m_input = *m_input,
        .m_cvars = m_registry,
        .m_dialogs = m_shell->GetDialogs(),
        .m_toasts = m_shell->GetToasts(),
        .m_cook = m_cook ? std::function<void()>([this] { m_cook->Cook(); }) : std::function<void()>(),
        .m_extractMaterials = m_cook
            ? std::function<void(const std::string&)>([this](const std::string& model) { m_cook->ExtractMaterials(model); })
            : std::function<void(const std::string&)>(),
        .m_reveal =
            [this](const std::string& path) {
                m_assetBrowser->Select({path});
                m_shell->GetPanels().Focus("assets");
            },
        .m_open =
            [this](const std::string& path) {
                for (const editor::AssetCatalogEntry& entry : m_assetCatalog->GetData().m_entries)
                {
                    if (entry.m_path == path)
                    {
                        static_cast<void>(m_documents->Open(entry));
                        return;
                    }
                }
            }});
    m_graphClipboard = std::make_unique<editor::GraphFragment>();
    m_documents = std::make_unique<editor::AssetDocumentHost>(*m_documentContext);
    m_documents->Register(core::AssetType::Texture,
                          [this](const editor::AssetCatalogEntry& entry, std::vector<std::string>& errors) {
                              return editor::TextureEditor::Open(*m_documentContext, entry, errors);
                          });
    m_documents->Register(core::AssetType::Material,
                          [this](const editor::AssetCatalogEntry& entry, std::vector<std::string>& errors) {
                              // A graph and a material written by hand are both materials: the source says which.
                              if (entry.m_file.extension() != assetmeta::MaterialGraphFile::kExtension)
                              {
                                  return editor::MaterialEditor::Open(*m_documentContext, entry, errors, &*m_materialNodes);
                              }
                              editor::GraphShaderJobDesc job = m_graphShaderJob;
                              job.m_shaders = m_materialShaders.get();
                              job.m_timeout = std::chrono::seconds(std::max(CVarCompileTimeout.Get(), 1));
                              return editor::MaterialGraphEditor::Open(*m_documentContext, entry, *m_materialNodes,
                                                                       *m_graphClipboard, std::move(job), errors);
                          });
    m_documents->Register(core::AssetType::Mesh,
                          [this](const editor::AssetCatalogEntry& entry, std::vector<std::string>& errors) {
                              return editor::MeshEditor::Open(*m_documentContext, entry, errors);
                          });
    AddDocumentCommands();
    if (const std::int32_t width = m_project->GetUserState().m_documentDetailsWidth; width > 0)
    {
        m_registry.Set("sys.Editor.Documents.DetailsWidth", width, core::CVarLayer::Runtime);
    }
}

void EditorApplication::AddDocumentCommands()
{
    const auto isActive = [this] { return m_documents->GetActive() != nullptr; };
    const auto add = [this, &isActive](const char* id, const char* label, ImGuiKeyChord shortcut,
                                       std::function<void()> execute) {
        m_shell->GetCommands().Add({.id = id,
                                    .label = label,
                                    .shortcut = shortcut,
                                    .panel = editor::EditorShell::kDocumentPanel,
                                    .execute = std::move(execute),
                                    .isEnabled = isActive});
    };
    add("document.save", "Save Asset", ImGuiMod_Ctrl | ImGuiKey_S,
        [this] { static_cast<void>(m_documents->GetActive()->ApplyChanges()); });
    add("document.undo", "Undo", ImGuiMod_Ctrl | ImGuiKey_Z, [this] { m_documents->GetActive()->Undo(); });
    add("document.redo", "Redo", ImGuiMod_Ctrl | ImGuiKey_Y, [this] { m_documents->GetActive()->Redo(); });
    add("document.close", "Close Asset", ImGuiMod_Ctrl | ImGuiKey_W,
        [this] { m_documents->Close(m_documents->GetActive()->GetAsset()); });
}

void EditorApplication::DrawDocumentTabs()
{
    const editorui::PanelHost& panels = m_shell->GetPanels();
    const float height = editor::AssetDocumentHost::kTabHeight * m_theme->GetScale();
    char title[128]; // Without an allocation in each frame.
    std::snprintf(title, sizeof(title), "Scene - %s", m_scene ? m_scene->GetName().c_str() : "No Scene");
    m_documents->DrawTabs({panels.GetCentralPosition(), ImVec2(panels.GetCentralSize().x, height)},
                          {.title = title, .isModified = m_document && m_document->IsModified()});
}

void EditorApplication::DrawDocument(float seconds)
{
    m_drawnDocument = m_documents->GetActive();
    if (m_drawnDocument != nullptr)
    {
        m_documents->Draw(m_shell->GetPanels(), seconds,
                          m_splash->IsActive() || m_shell->GetDialogs().GetPendingCount() > 0);
    }
}

void EditorApplication::ExtractDocument(engine::FrameProxy& proxy)
{
    const editor::PreviewFrame frame = m_drawnDocument->GetPreviewFrame();
    const bool hasImage = frame.m_image != renderer::ImGuiTextureId::Invalid;
    proxy.m_sceneExtent = hasImage ? frame.m_extent : rhi::Extent2D{};
    proxy.m_sceneImage = frame.m_image;
    const engine::World* const world = frame.m_world != nullptr ? frame.m_world : m_emptyWorld.get();
    const editor::EditorCamera& camera = frame.m_camera != nullptr ? *frame.m_camera : m_viewport->GetCamera();
    m_scene->ExtractPreview(*world, camera, proxy.m_sceneExtent, proxy.m_scene);
    // After the extraction, which resets it.
    proxy.m_scene.view = frame.m_view;
    proxy.m_texturePreview = frame.m_texture;
    if (frame.m_texture)
    {
        m_scene->GetExtractor().UseTexture(frame.m_texture->texture);
    }
}

void EditorApplication::UpdateDocuments()
{
    if (m_assetCatalog->GetGeneration() != m_documentGeneration)
    {
        m_documentGeneration = m_assetCatalog->GetGeneration();
        m_documents->OnAssetsChanged();
    }
    // --open-asset, once there is a scene and the catalog has the assets.
    if (m_hasOpenedAssets || m_options.openAsset.empty() || m_assetCatalog->GetGeneration() == 0
        || m_assetCatalog->IsScanning() || m_scene->GetStatus() != editor::SceneSessionStatus::Ready
        || !m_pendingScene.empty() || m_splash->IsActive()
        || m_scene->GetGeneration() != m_sceneGeneration) // Taking another scene shows it.
    {
        return;
    }
    m_hasOpenedAssets = true;
    m_readyFrames = 0;
    std::string_view rest = m_options.openAsset;
    while (!rest.empty())
    {
        const std::size_t comma = rest.find(',');
        const std::string_view path = rest.substr(0, comma);
        rest.remove_prefix(comma == std::string_view::npos ? rest.size() : comma + 1);
        bool isOpen = false;
        for (const editor::AssetCatalogEntry& entry : m_assetCatalog->GetData().m_entries)
        {
            if (entry.m_path == path)
            {
                isOpen = m_documents->Open(entry);
                break;
            }
        }
        if (!isOpen)
        {
            REALITY_LOG(LogEditorApp, Error, "--open-asset: cannot open {}", path);
            if (!m_options.screenshot.empty())
            {
                m_exitCode = EditorExitCode::Failure;
            }
        }
    }
}

} // namespace reality::editorapp
