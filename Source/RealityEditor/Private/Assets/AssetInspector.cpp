#include <RealityEditor/Assets/AssetInspector.h>

#include <RealityAssetMeta/AssetImporterKinds.h>
#include <RealityAssetMeta/AssetMetaTypes.h>
#include <RealityEditor/Assets/AssetBrowserPanel.h>
#include <RealityEditor/Assets/AssetCatalog.h>
#include <RealityEditor/Assets/AssetPresentation.h>
#include <RealityEditor/Assets/AssetSourceFinder.h>
#include <RealityEditor/Assets/CookPolicyReader.h>
#include <RealityEditor/Selection/Selection.h>
#include <RealityEditorUI/Icons/IconDrawing.h>
#include <RealityEditorUI/Theme/EditorTheme.h>
#include <RealityEditorUI/Theme/FontScope.h>
#include <RealityEditorUI/Toasts/ToastManager.h>
#include <RealityEditorUI/Widgets/Badge.h>
#include <RealityEditorUI/Widgets/Button.h>

#include <imgui.h>

#include <algorithm>
#include <filesystem>
#include <optional>
#include <utility>
#include <vector>

namespace reality::editor
{
namespace
{

std::string Join(const std::vector<std::string>& lines)
{
    std::string text;
    for (const std::string& line : lines)
    {
        text += (text.empty() ? "" : "\n") + line;
    }
    return text;
}

} // namespace

AssetInspector::AssetInspector(const AssetCatalog& catalog, const AssetBrowserPanel& browser,
                               const InspectorRegistry& registry, editorui::ToastManager& toasts)
    : m_catalog(catalog)
    , m_browser(browser)
    , m_view(registry, nullptr)
    , m_toasts(toasts)
{
    assetmeta::AssetMetaTypes::Register(m_types);
    m_types.Freeze();
}

void AssetInspector::Update(const Selection& scene)
{
    if (m_browser.GetSelectionRevision() != m_browserRevision)
    {
        m_browserRevision = m_browser.GetSelectionRevision();
        m_hasAssets = !m_browser.GetSelection().empty();
        m_isStale = true;
    }
    if (m_catalog.GetGeneration() != m_generation)
    {
        m_generation = m_catalog.GetGeneration();
        m_isStale = true;
    }
    m_isSelectionPending = m_isStale && m_document && m_document->IsModified();
    if (m_isStale && !m_isSelectionPending && m_generation != 0)
    {
        m_isStale = false;
        Load();
    }
    // With an entity selected the inspector is the one of the scene, so that what is selected in the browser can be
    // assigned to its fields, as in the previous editor.
    m_isActive = m_hasAssets && scene.IsEmpty();
}

void AssetInspector::EndFrame()
{
    if (m_document)
    {
        m_document->GetSession().EndFrame();
    }
}

void AssetInspector::Undo()
{
    if (m_document)
    {
        m_document->GetSession().Finish();
        static_cast<void>(m_document->GetHistory().Undo());
    }
}

void AssetInspector::Redo()
{
    if (m_document)
    {
        m_document->GetSession().Finish();
        static_cast<void>(m_document->GetHistory().Redo());
    }
}

void AssetInspector::Load()
{
    m_document.reset();
    m_message.clear();
    const std::span<const std::string> selected = m_browser.GetSelection();
    std::filesystem::path root;
    std::vector<std::string> paths;
    std::optional<assetmeta::AssetImporterKind> kind;
    for (const AssetCatalogEntry& entry : m_catalog.GetData().m_entries)
    {
        if (!std::ranges::binary_search(selected, entry.m_path))
        {
            continue;
        }
        const auto source = entry.m_file.empty() ? std::nullopt : AssetSourceFinder::Find(m_catalog.GetDesc(), entry.m_file);
        if (!source)
        {
            m_message = entry.m_path + " has no source file of its own: select the file that gives it.";
            return;
        }
        const auto next = assetmeta::AssetImporterKinds::FromSourcePath(source->second);
        if (!paths.empty() && next != kind)
        {
            m_message = "Select assets of the same type to edit them together.";
            return;
        }
        if (!paths.empty() && source->first != root)
        {
            m_message = "Select assets of the same source folder to edit them together.";
            return;
        }
        kind = next;
        root = source->first;
        paths.push_back(source->second);
    }
    if (paths.empty())
    {
        m_hasAssets = false; // Only folders.
        return;
    }
    std::vector<std::string> errors;
    if (auto policy = CookPolicyReader::Read(m_catalog.GetDesc(), m_types, errors))
    {
        m_document = AssetMetaDocument::Open(m_types, std::move(root), paths, std::move(*policy), errors);
    }
    if (!m_document)
    {
        m_message = Join(errors);
    }
}

void AssetInspector::Draw()
{
    if (!m_document)
    {
        ImGui::TextWrapped("%s", m_message.empty() ? "Reading the settings..." : m_message.c_str());
        return;
    }
    const std::span<const EditedAssetMeta> assets = m_document->GetAssets();
    const editorui::EditorPalette& palette = editorui::EditorTheme::Get().GetPalette();
    const std::string_view first = assets.front().m_sourcePath;
    const std::string name(first.substr(first.rfind('/') + 1));
    const std::string type(assetmeta::AssetImporterKinds::GetName(assets.front().m_meta.m_importer));

    editorui::Badge(type.c_str(), palette.accent);
    ImGui::SameLine();
    {
        const editorui::FontScope font(editorui::FontRole::Strong);
        if (assets.size() == 1)
        {
            ImGui::TextUnformatted(name.c_str());
        }
        else
        {
            ImGui::Text("%zu assets", assets.size());
        }
    }
    if (assets.size() == 1)
    {
        ImGui::TextDisabled("%s", assets.front().m_sourcePath.c_str());
    }
    else
    {
        editorui::Badge("Multi-Edit", palette.warning);
        ImGui::SameLine();
        ImGui::TextDisabled("What is edited changes in every one.");
    }
    if (m_isSelectionPending)
    {
        ImGui::PushStyleColor(ImGuiCol_Text, palette.warning);
        ImGui::TextWrapped("Apply or revert these changes to inspect the new selection.");
        ImGui::PopStyleColor();
    }
    DrawActions();
    if (m_document)
    {
        m_view.Draw(*m_document);
    }
}

void AssetInspector::DrawActions()
{
    const bool isModified = m_document->IsModified();
    ImGui::BeginDisabled(!isModified);
    const bool isApplied = editorui::Button("Apply", isModified ? editorui::ButtonStyle::Primary
                                                                 : editorui::ButtonStyle::Normal);
    ImGui::SameLine();
    const bool isReverted = editorui::Button("Revert");
    ImGui::EndDisabled();
    ImGui::SameLine();
    ImGui::BeginDisabled(!m_document->GetHistory().CanUndo());
    if (editorui::Button("Undo"))
    {
        Undo();
    }
    ImGui::EndDisabled();
    ImGui::SameLine();
    ImGui::BeginDisabled(!m_document->GetHistory().CanRedo());
    if (editorui::Button("Redo"))
    {
        Redo();
    }
    ImGui::EndDisabled();

    if (isApplied)
    {
        static_cast<void>(ApplyChanges());
    }
    else if (isReverted)
    {
        DiscardChanges();
    }
}

bool AssetInspector::HasUnappliedChanges() const
{
    return m_document && m_document->IsModified();
}

bool AssetInspector::ApplyChanges()
{
    if (!HasUnappliedChanges())
    {
        return true;
    }
    std::vector<std::string> errors;
    const std::vector<std::string> applied = m_document->Apply(errors);
    if (!applied.empty() && m_onApplied)
    {
        m_onApplied();
    }
    if (!errors.empty())
    {
        m_toasts.Show(editorui::MessageSeverity::Error, "Apply failed", Join(errors));
        return false;
    }
    m_toasts.Show(editorui::MessageSeverity::Success,
                  "Saved the settings of " + std::to_string(applied.size()) + " asset(s)",
                  m_onApplied ? "Cooking them..." : "They are cooked with the next build.");
    return true;
}

void AssetInspector::DiscardChanges()
{
    if (m_document)
    {
        m_document->Revert();
        m_isStale = true; // Read again, so that a change in the disk is seen.
    }
}

} // namespace reality::editor
