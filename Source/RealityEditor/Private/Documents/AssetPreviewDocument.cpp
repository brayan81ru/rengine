#include <RealityEditor/Documents/AssetPreviewDocument.h>

#include <RealityAssetMeta/AssetMetaTypes.h>
#include <RealityEditor/Assets/AssetCatalog.h>
#include <RealityEditor/Assets/AssetMetaDocument.h>
#include <RealityEditor/Assets/AssetPresentation.h>
#include <RealityEditor/Assets/AssetSourceFinder.h>
#include <RealityEditor/Assets/CookPolicyReader.h>
#include <RealityEditor/Documents/AssetDocumentArea.h>
#include <RealityEditor/Documents/AssetDocumentContext.h>
#include <RealityEditor/Scene/SceneSession.h>
#include <RealityEditorUI/Theme/EditorTheme.h>
#include <RealityEditorUI/Theme/FontScope.h>
#include <RealityEditorUI/Toasts/ToastManager.h>
#include <RealityEditorUI/Widgets/Badge.h>
#include <RealityEngine/RenderBridge/RenderMeshInfo.h>

#include <imgui.h>

namespace reality::editor
{

std::unique_ptr<IAssetDocument> AssetPreviewDocument::Open(AssetDocumentContext& context,
                                                           const AssetCatalogEntry& entry,
                                                           std::vector<std::string>& errors)
{
    if (!entry.m_isCooked)
    {
        errors.push_back(entry.m_path + " is not cooked yet.");
        return nullptr;
    }
    std::unique_ptr<AssetPreviewDocument> document(new AssetPreviewDocument(context, entry));
    // Without settings the asset is still seen.
    document->LoadSettings(errors);
    errors.clear();
    return document;
}

AssetPreviewDocument::AssetPreviewDocument(AssetDocumentContext& context, const AssetCatalogEntry& entry)
    : m_context(context)
    , m_asset(entry.m_id)
    , m_type(entry.m_type)
    , m_name("settings of " + entry.m_name)
    , m_settingsView(context.m_inspectors, &context.m_picker)
    , m_viewport(context.m_images, context.m_input)
{
    assetmeta::AssetMetaTypes::Register(m_types);
    m_types.Freeze();
    if (m_type == core::AssetType::Material)
    {
        m_stage.ShowMaterial(m_asset);
        m_viewport.FrameAsset(m_stage.GetBounds());
    }
    else
    {
        // Loads it; where it stands is known once it is loaded.
        m_stage.ShowMesh(m_asset, m_stage.GetBounds());
        m_viewport.FrameAsset(m_stage.GetBounds());
    }
}

AssetPreviewDocument::~AssetPreviewDocument() = default;

void AssetPreviewDocument::LoadSettings(std::vector<std::string>& errors)
{
    m_settings.reset();
    const AssetCatalogEntry* const entry = m_context.m_catalog.Find(m_asset);
    if (entry == nullptr || entry->m_file.empty())
    {
        return;
    }
    const AssetCatalogDesc& desc = m_context.m_catalog.GetDesc();
    auto source = AssetSourceFinder::Find(desc, entry->m_file);
    if (!source)
    {
        return;
    }
    if (auto policy = CookPolicyReader::Read(desc, m_types, errors))
    {
        const std::string paths[] = {source->second};
        m_settings = AssetMetaDocument::Open(m_types, std::move(source->first), paths, std::move(*policy), errors);
    }
}

void AssetPreviewDocument::Draw(const AssetDocumentArea& area)
{
    if (m_type == core::AssetType::Mesh && !m_hasBounds)
    {
        const engine::RenderMeshInfo* const info = m_context.m_session.FindMesh(m_asset);
        if (info != nullptr && !info->bounds.IsEmpty())
        {
            m_stage.ShowMesh(m_asset, info->bounds);
            m_hasBounds = true;
            if (!m_isFramed)
            {
                m_viewport.FrameAsset(m_stage.GetBounds());
                m_isFramed = true;
            }
        }
    }
    m_stage.Update();
    const bool isLoading =
        (m_type == core::AssetType::Mesh && !m_hasBounds) || m_context.m_session.GetPendingAssets() > 0;
    m_viewport.Draw(m_stage, {.area = area.m_rect,
                              .seconds = area.m_seconds,
                              .isResizing = area.m_isResizing,
                              .isInputBlocked = area.m_isInputBlocked,
                              .message = isLoading ? "Loading..." : ""});
}

void AssetPreviewDocument::DrawDetails()
{
    const AssetCatalogEntry* const entry = m_context.m_catalog.Find(m_asset);
    if (entry == nullptr)
    {
        ImGui::TextWrapped("This asset is no longer in the project.");
        return;
    }
    editorui::Badge(AssetPresentation::GetTypeName(entry->m_type), editorui::EditorTheme::Get().GetPalette().accent);
    ImGui::SameLine();
    {
        const editorui::FontScope font(editorui::FontRole::Strong);
        ImGui::TextUnformatted(entry->m_name.c_str());
    }
    ImGui::TextDisabled("%s", entry->m_path.c_str());
    if (!m_settings)
    {
        ImGui::TextWrapped("It has no source file of its own: it comes from another one.");
        return;
    }
    ImGui::Separator();
    m_settingsView.Draw(*m_settings);
}

PreviewFrame AssetPreviewDocument::GetPreviewFrame() const
{
    return m_viewport.MakeFrame(m_stage, m_asset.m_value);
}

void AssetPreviewDocument::OnAssetsChanged()
{
    m_hasBounds = false;
    if (!HasUnappliedChanges())
    {
        std::vector<std::string> errors;
        LoadSettings(errors);
    }
}

bool AssetPreviewDocument::HasUnappliedChanges() const
{
    return m_settings && m_settings->IsModified();
}

bool AssetPreviewDocument::ApplyChanges()
{
    if (!HasUnappliedChanges())
    {
        return true;
    }
    m_settings->GetSession().Finish();
    std::vector<std::string> errors;
    const std::vector<std::string> applied = m_settings->Apply(errors);
    if (!applied.empty() && m_context.m_cook)
    {
        m_context.m_cook();
    }
    if (!errors.empty())
    {
        std::string message;
        for (const std::string& error : errors)
        {
            message += (message.empty() ? "" : "\n") + error;
        }
        m_context.m_toasts.Show(editorui::MessageSeverity::Error, "Save failed", message);
        return false;
    }
    m_context.m_toasts.Show(editorui::MessageSeverity::Success, "Saved the " + m_name);
    return true;
}

void AssetPreviewDocument::DiscardChanges()
{
    std::vector<std::string> errors;
    LoadSettings(errors);
}

void AssetPreviewDocument::Undo()
{
    if (m_settings)
    {
        m_settings->GetSession().Finish();
        static_cast<void>(m_settings->GetHistory().Undo());
    }
}

void AssetPreviewDocument::Redo()
{
    if (m_settings)
    {
        m_settings->GetSession().Finish();
        static_cast<void>(m_settings->GetHistory().Redo());
    }
}

void AssetPreviewDocument::EndFrame()
{
    if (m_settings)
    {
        m_settings->GetSession().EndFrame();
    }
}

} // namespace reality::editor
