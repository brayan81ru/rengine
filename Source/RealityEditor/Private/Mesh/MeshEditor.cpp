#include <RealityCore/Formats/EngineContent.h>
#include <RealityEditor/Mesh/MeshEditor.h>

#include <RealityAssetMeta/AssetMetaTypes.h>
#include <RealityCore/Assets/AssetLoader.h>
#include <RealityEditor/Assets/AssetCatalog.h>
#include <RealityEditor/Assets/AssetMetaDocument.h>
#include <RealityEditor/Assets/AssetPicker.h>
#include <RealityEditor/Assets/AssetPresentation.h>
#include <RealityEditor/Assets/AssetSourceFinder.h>
#include <RealityEditor/Assets/CookPolicyReader.h>
#include <RealityEditor/Documents/AssetDocumentArea.h>
#include <RealityEditor/Documents/AssetDocumentContext.h>
#include <RealityEditor/Mesh/MeshMaterialSlots.h>
#include <RealityEditor/Scene/SceneSession.h>
#include <RealityEditorUI/Theme/EditorTheme.h>
#include <RealityEditorUI/Theme/FontScope.h>
#include <RealityEditorUI/Toasts/ToastManager.h>
#include <RealityEditorUI/Widgets/Badge.h>
#include <RealityEditorUI/Widgets/Button.h>
#include <RealityEditorUI/Widgets/HelpText.h>
#include <RealityEditorUI/Widgets/PropertyRow.h>
#include <RealityEditorUI/Widgets/Section.h>

#include <imgui.h>

#include <algorithm>
#include <cstdio>
#include <utility>

namespace reality::editor
{
namespace
{

void Fact(const char* label, const char* tooltip, const char* value)
{
    editorui::PropertyRow row({.label = label, .tooltip = tooltip});
    ImGui::AlignTextToFramePadding();
    ImGui::TextUnformatted(value);
    static_cast<void>(row.End());
}

// The source is in a folder that the editor may write, and not in the content of the engine.
bool IsInProject(const AssetCatalogDesc& desc, const std::filesystem::path& file, std::string& relativePath)
{
    for (const AssetSourceRoot& root : desc.m_roots)
    {
        if (!root.m_prefix.empty())
        {
            continue;
        }
        AssetCatalogDesc only;
        only.m_roots.push_back(root);
        if (auto found = AssetSourceFinder::Find(only, file))
        {
            relativePath = std::move(found->second);
            return true;
        }
    }
    return false;
}

} // namespace

std::unique_ptr<IAssetDocument> MeshEditor::Open(AssetDocumentContext& context, const AssetCatalogEntry& entry,
                                                 std::vector<std::string>& errors)
{
    if (!entry.m_isCooked)
    {
        errors.push_back(entry.m_path + " is not cooked yet.");
        return nullptr;
    }
    std::unique_ptr<MeshEditor> created(new MeshEditor(context, entry));
    // Without settings the mesh is still seen.
    created->LoadSettings(errors);
    errors.clear();
    return created;
}

MeshEditor::MeshEditor(AssetDocumentContext& context, const AssetCatalogEntry& entry)
    : m_context(context)
    , m_asset(entry.m_id)
    , m_name("settings of " + entry.m_name)
    , m_settingsView(context.m_inspectors, &context.m_picker)
    , m_viewport(context.m_images, context.m_input)
{
    assetmeta::AssetMetaTypes::Register(m_types);
    m_types.Freeze();
    // The materials have their own rows.
    m_settingsView.Hide("Import");
    m_settingsView.SetAutoHeight();
    m_loading = m_context.m_session.GetLoader().Load<core::MeshView>(m_asset);
    // Loads it in the renderer; where it stands is known once it is read.
    m_stage.ShowMesh(m_asset, m_stage.GetBounds());
    m_viewport.FrameAsset(m_stage.GetBounds());
}

MeshEditor::~MeshEditor() = default;

void MeshEditor::LoadSettings(std::vector<std::string>& errors)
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

void MeshEditor::ReadLoaded()
{
    if (m_loading.IsNull() || m_loading.GetStatus() == core::AssetLoadStatus::Pending)
    {
        return;
    }
    if (const core::MeshView* const mesh = m_loading.Get())
    {
        m_facts = MeshFacts::Read(*mesh);
        m_stage.ShowMesh(m_asset, m_facts->m_bounds);
        if (!m_isFramed)
        {
            m_viewport.FrameAsset(m_stage.GetBounds());
            m_isFramed = true;
        }
        m_isShownStale = true;
    }
    m_loading = {};
}

// The materials that are chosen take the place of those of the cooked mesh.
void MeshEditor::SyncMaterials()
{
    const assetmeta::ModelImportSettings* const settings =
        m_settings ? MeshMaterialSlots::GetImport(*m_settings) : nullptr;
    if (!m_facts || (!m_isShownStale && (settings == nullptr || *settings == m_shown)))
    {
        return;
    }
    m_isShownStale = false;
    m_shown = settings != nullptr ? *settings : assetmeta::ModelImportSettings{};
    for (std::size_t slot = 0; slot < m_facts->m_slots.size(); ++slot)
    {
        core::AssetId material{};
        if (m_shown.m_materialMode == assetmeta::ModelMaterialMode::External)
        {
            material = MeshMaterialSlots::GetMaterial(m_shown, *m_facts, slot, m_context.m_catalog);
            // None in the .rmeta: the default one once cooked.
            if (material.m_value == 0 && MeshMaterialSlots::Find(m_shown, *m_facts, slot).has_value())
            {
                material = core::EngineContent::kDefaultMaterial;
            }
        }
        // Zero: that of the cooked mesh, also until the chosen one is cooked.
        const AssetCatalogEntry* const found = m_context.m_catalog.Find(material);
        const bool isShown = found != nullptr && found->m_isCooked && material != m_facts->m_slots[slot].m_material;
        m_stage.SetMeshMaterial(slot, isShown ? material : core::AssetId{});
    }
}

void MeshEditor::Draw(const AssetDocumentArea& area)
{
    ReadLoaded();
    SyncMaterials();
    m_stage.Update();
    const bool isLoading = !m_loading.IsNull() || m_context.m_session.GetPendingAssets() > 0;
    m_viewport.Draw(m_stage, {.area = area.m_rect,
                              .seconds = area.m_seconds,
                              .isResizing = area.m_isResizing,
                              .isInputBlocked = area.m_isInputBlocked,
                              .message = isLoading          ? "Loading..."
                                  : !m_facts.has_value() ? "The mesh cannot be read"
                                                         : "",
                              .lodCount = m_facts ? static_cast<int>(m_facts->m_lods.size()) : 0});
}

void MeshEditor::DrawDetails()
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
    if (editorui::Button("Frame Preview"))
    {
        m_viewport.FrameAsset(m_stage.GetBounds());
    }
    ImGui::Separator();
    DrawFacts();
    DrawSlots();
    if (!editorui::SectionHeader("Level of Detail and Meshlet Settings", editorui::Icon::Sliders))
    {
        return;
    }
    if (m_settings)
    {
        m_settingsView.Draw(*m_settings);
    }
    else
    {
        ImGui::TextWrapped("It has no source file of its own: it comes from another one.");
    }
}

void MeshEditor::DrawFacts()
{
    if (!m_facts)
    {
        editorui::MutedText("Reading the mesh...");
        return;
    }
    const MeshFacts& facts = *m_facts;
    char text[96];
    if (editorui::SectionHeader("Mesh", editorui::Icon::Mesh))
    {
        const glm::vec3 size = facts.m_bounds.GetMax() - facts.m_bounds.GetMin();
        const glm::vec3 low = facts.m_bounds.GetMin();
        const glm::vec3 high = facts.m_bounds.GetMax();
        std::snprintf(text, sizeof(text), "%.3f x %.3f x %.3f m", static_cast<double>(size.x),
                      static_cast<double>(size.y), static_cast<double>(size.z));
        Fact("Size", "Of the box around every level of detail: X, Y and Z.", text);
        std::snprintf(text, sizeof(text), "%.3f, %.3f, %.3f", static_cast<double>(low.x), static_cast<double>(low.y),
                      static_cast<double>(low.z));
        Fact("Bounds min", "Meters, in the space of the mesh.", text);
        std::snprintf(text, sizeof(text), "%.3f, %.3f, %.3f", static_cast<double>(high.x),
                      static_cast<double>(high.y), static_cast<double>(high.z));
        Fact("Bounds max", "Meters, in the space of the mesh.", text);
        if (facts.m_clusters != 0)
        {
            std::snprintf(text, sizeof(text), "%u in %u groups", facts.m_clusters, facts.m_clusterGroups);
        }
        else
        {
            std::snprintf(text, sizeof(text), "None: drawn with its LODs");
        }
        Fact("Meshlets", "Clusters of all the levels of their hierarchy.", text);
        Fact("Second UVs", "A second set of texture coordinates.", facts.m_hasSecondTexCoords ? "Yes" : "No");
        Fact("Vertex colors", "A color in each vertex.", facts.m_hasColors ? "Yes" : "No");
    }
    if (editorui::SectionHeader("Level of Detail", editorui::Icon::Mesh)
        && ImGui::BeginTable("##Lods", 4, ImGuiTableFlags_RowBg | ImGuiTableFlags_BordersInnerH))
    {
        ImGui::TableSetupColumn("LOD");
        ImGui::TableSetupColumn("Vertices");
        ImGui::TableSetupColumn("Triangles");
        ImGui::TableSetupColumn("Error (m)");
        ImGui::TableHeadersRow();
        for (std::size_t i = 0; i < facts.m_lods.size(); ++i)
        {
            const MeshFacts::Lod& lod = facts.m_lods[i];
            ImGui::TableNextColumn();
            ImGui::Text("%zu", i);
            ImGui::TableNextColumn();
            ImGui::Text("%u", lod.m_vertices);
            ImGui::TableNextColumn();
            ImGui::Text("%u", lod.m_triangles);
            ImGui::TableNextColumn();
            ImGui::Text("%.4f", static_cast<double>(lod.m_error));
        }
        ImGui::EndTable();
    }
}

void MeshEditor::DrawSlots()
{
    if (!m_facts || !editorui::SectionHeader("Material Slots", editorui::Icon::Material))
    {
        return;
    }
    const assetmeta::ModelImportSettings* const settings =
        m_settings ? MeshMaterialSlots::GetImport(*m_settings) : nullptr;
    const bool isExternal = settings != nullptr && settings->m_materialMode == assetmeta::ModelMaterialMode::External;
    std::optional<std::pair<std::size_t, core::AssetId>> chosen;
    for (std::size_t slot = 0; slot < m_facts->m_slots.size(); ++slot)
    {
        const MeshFacts::Slot& facts = m_facts->m_slots[slot];
        core::AssetId material = isExternal
            ? MeshMaterialSlots::GetMaterial(*settings, *m_facts, slot, m_context.m_catalog)
            : facts.m_material;
        char label[96];
        if (facts.m_name.empty())
        {
            std::snprintf(label, sizeof(label), "Slot %zu", slot);
        }
        else
        {
            std::snprintf(label, sizeof(label), "%s", facts.m_name.c_str());
        }
        char tooltip[64];
        std::snprintf(tooltip, sizeof(tooltip), "Slot %zu: %u triangles in LOD 0.", slot, facts.m_triangles);
        ImGui::PushID(static_cast<int>(slot));
        editorui::PropertyRow row({.label = label, .tooltip = tooltip, .isEnabled = isExternal});
        const editorui::EditResult result = m_context.m_picker.Draw(material, core::AssetType::Material, false);
        static_cast<void>(row.End());
        ImGui::PopID();
        if (result.changed && isExternal)
        {
            chosen.emplace(slot, material);
        }
    }
    if (chosen)
    {
        static_cast<void>(MeshMaterialSlots::Assign(*m_settings, *m_facts, chosen->first,
                                                    m_context.m_catalog.Find(chosen->second)));
    }
    if (settings == nullptr || isExternal)
    {
        return;
    }
    ImGui::PushTextWrapPos(0.0f);
    editorui::MutedText("They are those of the model. Extract them to edit them and to choose others.");
    ImGui::PopTextWrapPos();
    const AssetCatalogEntry* const entry = m_context.m_catalog.Find(m_asset);
    std::string source;
    const bool canExtract = entry != nullptr && m_context.m_extractMaterials && !HasUnappliedChanges()
        && IsInProject(m_context.m_catalog.GetDesc(), entry->m_file, source);
    ImGui::BeginDisabled(!canExtract);
    if (editorui::Button("Extract Materials"))
    {
        m_context.m_extractMaterials(source);
        m_context.m_toasts.Show(editorui::MessageSeverity::Info, "Extracting the materials", source);
    }
    ImGui::EndDisabled();
    ImGui::SetItemTooltip("Writes the materials of the model as assets of their own, next to it.");
}

PreviewFrame MeshEditor::GetPreviewFrame() const
{
    return m_viewport.MakeFrame(m_stage, m_asset.m_value);
}

// Cooked again: what was read is shown until the new one is.
void MeshEditor::OnAssetsChanged()
{
    m_loading = m_context.m_session.GetLoader().Load<core::MeshView>(m_asset);
    m_isShownStale = true;
    if (!HasUnappliedChanges())
    {
        std::vector<std::string> errors;
        LoadSettings(errors);
    }
}

bool MeshEditor::HasUnappliedChanges() const
{
    return m_settings && m_settings->IsModified();
}

bool MeshEditor::ApplyChanges()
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

void MeshEditor::DiscardChanges()
{
    std::vector<std::string> errors;
    LoadSettings(errors);
    m_isShownStale = true;
}

void MeshEditor::Undo()
{
    if (m_settings)
    {
        m_settings->GetSession().Finish();
        static_cast<void>(m_settings->GetHistory().Undo());
    }
}

void MeshEditor::Redo()
{
    if (m_settings)
    {
        m_settings->GetSession().Finish();
        static_cast<void>(m_settings->GetHistory().Redo());
    }
}

void MeshEditor::EndFrame()
{
    if (m_settings)
    {
        m_settings->GetSession().EndFrame();
    }
    SyncMaterials();
}

} // namespace reality::editor
