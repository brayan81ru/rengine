#include <RealityEditor/Material/MaterialEditor.h>

#include <RealityAssetMeta/Material/MaterialWriter.h>
#include <RealityCore/Assets/MaterialView.h>
#include <RealityCore/Material/MaterialShaderRegistry.h>
#include <RealityCore/Platform/FileSystem.h>
#include <RealityCore/Platform/Paths.h>
#include <RealityCore/Reflection/PropertyMetadata.h>
#include <RealityEditor/Assets/AssetCatalog.h>
#include <RealityEditor/Assets/AssetPicker.h>
#include <RealityEditor/Assets/AssetPresentation.h>
#include <RealityEditor/Documents/AssetDocumentArea.h>
#include <RealityEditor/Documents/AssetDocumentContext.h>
#include <RealityEditor/Inspector/InspectorContext.h>
#include <RealityEditor/Inspector/PropertyTree.h>
#include <RealityEditor/Material/MaterialDocument.h>
#include <RealityEditor/Material/MaterialLivePreview.h>
#include <RealityEditor/Properties/PropertyHandle.h>
#include <RealityEditor/Scene/SceneSession.h>
#include <RealityEditorUI/Theme/EditorTheme.h>
#include <RealityEditorUI/Theme/FontScope.h>
#include <RealityEditorUI/Toasts/ToastManager.h>
#include <RealityEditorUI/Widgets/Badge.h>
#include <RealityEditorUI/Widgets/Button.h>
#include <RealityEditorUI/Widgets/ComboField.h>
#include <RealityEditorUI/Widgets/HelpText.h>
#include <RealityEditorUI/Widgets/PropertyRow.h>
#include <RealityEditorUI/Widgets/SearchField.h>
#include <RealityEditorUI/Widgets/Section.h>

#include <imgui.h>

#include <algorithm>
#include <string_view>
#include <utility>
#include <variant>

namespace reality::editor
{
namespace
{

struct Group
{
    std::string_view category{};
    std::vector<PropertyAddress> rows{};
};

std::string_view CategoryOf(const core::Metadata& metadata)
{
    const auto found = metadata.find(core::PropertyMetadata::kCategory);
    const std::string* const text = found == metadata.end() ? nullptr : std::get_if<std::string>(&found->second);
    return text != nullptr ? std::string_view(*text) : std::string_view("Parameters");
}

// Without the word that says what it is: "BaseColorFactor" and "BaseColorTexture" are both of "BaseColor".
std::string_view Stem(std::string_view name)
{
    for (const std::string_view suffix : {"Factor", "Scale", "Strength", "Texture"})
    {
        if (name.size() > suffix.size() && name.ends_with(suffix))
        {
            return name.substr(0, name.size() - suffix.size());
        }
    }
    return name;
}

Group& GroupOf(std::vector<Group>& groups, std::string_view category)
{
    const auto found = std::ranges::find(groups, category, &Group::category);
    return found != groups.end() ? *found : groups.emplace_back(Group{category, {}});
}

// The parameters and textures by the category that the shader gives them, each texture after its factor.
std::vector<Group> MakeGroups(const MaterialPropertySource& source)
{
    std::vector<Group> groups;
    for (PropertyAddress& address : source.GetParameters())
    {
        GroupOf(groups, CategoryOf(*source.Describe(address).m_metadata)).rows.push_back(std::move(address));
    }
    for (PropertyAddress& address : source.GetTextures())
    {
        std::vector<PropertyAddress>& rows =
            GroupOf(groups, CategoryOf(*source.Describe(address).m_metadata)).rows;
        const std::string_view stem = Stem(address.m_path);
        std::size_t at = rows.size();
        for (std::size_t i = 0; i < rows.size(); ++i)
        {
            if (rows[i].m_component == "Parameters" && stem.find(Stem(rows[i].m_path)) != std::string_view::npos)
            {
                at = i + 1;
            }
        }
        rows.insert(rows.begin() + static_cast<std::ptrdiff_t>(at), std::move(address));
    }
    for (PropertyAddress& address : source.GetOptions())
    {
        GroupOf(groups, "Options").rows.push_back(std::move(address));
    }
    return groups;
}

PropertyHandle Handle(MaterialDocument& document, PropertyAddress address)
{
    return {document.GetProperties(), {PropertyObject{}}, std::move(address)};
}

void DrawSampling(const InspectorContext& context, MaterialDocument& document, const PropertyAddress& texture)
{
    const PropertyValue value = document.GetProperties().Read({}, texture);
    const core::AssetId* const id = value.Get<core::AssetId>();
    if (id == nullptr || *id == core::AssetId{})
    {
        return;
    }
    ImGui::PushID(texture.m_path.c_str());
    ImGui::Indent();
    if (ImGui::TreeNodeEx("Sampling", ImGuiTreeNodeFlags_NoTreePushOnOpen))
    {
        for (const char* const suffix : {".AddressU", ".AddressV", ".Filter", ".TexCoord"})
        {
            PropertyTree::DrawProperty(context, Handle(document, {texture.m_component, texture.m_path + suffix}));
        }
    }
    ImGui::Unindent();
    ImGui::PopID();
}

void DrawShader(const core::MaterialShaderRegistry& shaders, MaterialDocument& document)
{
    const std::vector<const core::MaterialShaderDesc*> all = shaders.GetShaders();
    std::vector<const char*> names;
    std::optional<std::size_t> selected;
    for (std::size_t i = 0; i < all.size(); ++i)
    {
        names.push_back(all[i]->m_name.c_str());
        if (all[i]->m_name == document.GetSource().m_shader)
        {
            selected = i;
        }
    }
    editorui::PropertyRow row(
        {.label = "Shader", .tooltip = "The material shader: what the parameters and the textures are."});
    const editorui::EditResult result = editorui::ComboField("##Value", selected, names);
    static_cast<void>(row.End());
    if (result.changed && selected && *selected < all.size())
    {
        static_cast<void>(document.SetShader(all[*selected]->m_name));
    }
}

} // namespace

std::unique_ptr<IAssetDocument> MaterialEditor::Open(AssetDocumentContext& context, const AssetCatalogEntry& entry,
                                                     std::vector<std::string>& errors,
                                                     const assetmeta::MaterialNodeLibrary* nodes)
{
    auto document = MaterialDocument::Open(entry, context.m_catalog, context.m_shaders, errors, nodes);
    if (!document)
    {
        return nullptr;
    }
    return std::unique_ptr<IAssetDocument>(new MaterialEditor(context, entry, std::move(document)));
}

MaterialEditor::MaterialEditor(AssetDocumentContext& context, const AssetCatalogEntry& entry,
                               std::unique_ptr<MaterialDocument> document)
    : m_context(context)
    , m_asset(entry.m_id)
    , m_name("material " + entry.m_name)
    , m_document(std::move(document))
    , m_live(std::make_unique<MaterialLivePreview>(context.m_session.GetExtractor(), entry.m_id))
    , m_viewport(context.m_images, context.m_input)
{
    m_stage.ShowMaterial(m_asset);
    m_viewport.FrameAsset(m_stage.GetBounds());
}

MaterialEditor::~MaterialEditor() = default;

// What the engine draws: the cooked file, or the material as it is edited.
void MaterialEditor::Sync()
{
    const std::optional<assetmeta::MaterialDescription>& description = m_document->GetDescription();
    const AssetCatalogEntry* const entry = m_context.m_catalog.Find(m_asset);
    const bool isCooked = entry != nullptr && entry->m_isCooked;
    if (!m_document->IsModified() && !m_isWaitingForCook && isCooked)
    {
        m_live->Stop();
        return;
    }
    if (!description) // The last valid one stays.
    {
        return;
    }
    const auto isMissing = [this](const assetmeta::MaterialDescription::Texture& texture) {
        const AssetCatalogEntry* const found = m_context.m_catalog.Find(texture.m_texture);
        return found == nullptr || !found->m_isCooked;
    };
    if (std::ranges::none_of(description->m_textures, isMissing))
    {
        m_live->Show(*description);
        return;
    }
    // A texture that is not cooked yet is left out until it is.
    assetmeta::MaterialDescription shown = *description;
    std::erase_if(shown.m_textures, isMissing);
    m_live->Show(shown);
}

// The cooked file says what the editor shows: the draft is not needed any more.
bool MaterialEditor::IsCooked()
{
    const std::optional<assetmeta::MaterialDescription>& description = m_document->GetDescription();
    const AssetCatalogEntry* const entry = m_context.m_catalog.Find(m_asset);
    if (!description || entry == nullptr)
    {
        return false;
    }
    const auto relative = core::Paths::FromUtf8(entry->m_cookedPath);
    const auto bytes = relative
        ? core::FileSystem::ReadBinary(m_context.m_catalog.GetDesc().m_cookedDirectory / *relative)
        : std::nullopt;
    core::MaterialView view;
    return bytes && core::MaterialView::Open(*bytes, view) == core::AssetReadResult::Success
        && assetmeta::MaterialWriter::Read(view) == *description;
}

void MaterialEditor::Draw(const AssetDocumentArea& area)
{
    Sync();
    m_stage.Update();
    const std::vector<std::string>& errors = m_document->GetErrors();
    const std::string_view message = !errors.empty()    ? std::string_view(errors.front())
        : m_context.m_session.GetPendingAssets() > 0 ? std::string_view("Loading...")
                                                     : std::string_view();
    m_viewport.Draw(m_stage, {.area = area.m_rect,
                              .seconds = area.m_seconds,
                              .isResizing = area.m_isResizing,
                              .isInputBlocked = area.m_isInputBlocked,
                              .message = message});
}

void MaterialEditor::DrawDetails()
{
    const AssetCatalogEntry* const entry = m_context.m_catalog.Find(m_asset);
    if (entry == nullptr)
    {
        ImGui::TextWrapped("This asset is no longer in the project.");
        return;
    }
    const editorui::EditorPalette& palette = editorui::EditorTheme::Get().GetPalette();
    const bool isInstance = m_document->GetSource().m_isInstance;
    editorui::Badge(isInstance ? "Material Instance" : AssetPresentation::GetTypeName(entry->m_type), palette.accent);
    ImGui::SameLine();
    {
        const editorui::FontScope font(editorui::FontRole::Strong);
        ImGui::TextUnformatted(entry->m_name.c_str());
    }
    ImGui::TextDisabled("%s", entry->m_path.c_str());
    const std::optional<assetmeta::MaterialDescription>& description = m_document->GetDescription();
    if (!m_document->GetErrors().empty())
    {
        ImGui::PushStyleColor(ImGuiCol_Text, palette.error);
        for (const std::string& error : m_document->GetErrors())
        {
            ImGui::TextWrapped("%s", error.c_str());
        }
        ImGui::PopStyleColor();
    }
    else if (description && std::ranges::any_of(description->m_textures, [this](const auto& texture) {
                 const AssetCatalogEntry* const found = m_context.m_catalog.Find(texture.m_texture);
                 return found == nullptr || !found->m_isCooked;
             }))
    {
        editorui::MutedText("Some textures are seen once the material is saved and cooked.");
    }
    editorui::SearchField("##MaterialSearch", m_search, "Search parameters...");
    ImGui::Separator();

    MaterialPropertySource& properties = m_document->GetProperties();
    const InspectorContext context{.registry = m_context.m_inspectors,
                                   .session = m_document->GetSession(),
                                   .filter = m_search,
                                   .overrides = isInstance ? &properties : nullptr,
                                   .assets = &m_context.m_picker};
    if (editorui::SectionHeader("Material", editorui::Icon::Material))
    {
        if (isInstance)
        {
            core::AssetId parent{};
            if (const PropertyValue value = properties.Read({}, {"Material", "Parent"}))
            {
                parent = *value.Get<core::AssetId>();
            }
            editorui::PropertyRow row(
                {.label = "Parent", .tooltip = "The material that this instance takes its values from."});
            const editorui::EditResult result =
                m_context.m_picker.Draw(parent, core::AssetType::Material, false, false);
            static_cast<void>(row.End());
            if (result.changed && !m_document->SetParent(parent))
            {
                m_context.m_toasts.Show(editorui::MessageSeverity::Warning, "It cannot be the parent",
                                        "It is this material or one of its instances, or it cannot be read.");
            }
        }
        else
        {
            DrawShader(m_context.m_shaders, *m_document);
        }
        PropertyTree::DrawProperty(context, Handle(*m_document, {"Material", "BlendMode"}));
        PropertyTree::DrawProperty(context, Handle(*m_document, {"Material", "TwoSided"}));
        const PropertyValue blend = properties.Read({}, {"Material", "BlendMode"});
        if (const auto* const mode = blend.Get<core::MaterialBlendMode>();
            mode != nullptr && *mode == core::MaterialBlendMode::Masked)
        {
            PropertyTree::DrawProperty(context, Handle(*m_document, {"Material", "AlphaCutoff"}));
        }
        if (editorui::Button("Frame Preview"))
        {
            m_viewport.FrameAsset(m_stage.GetBounds());
        }
    }
    // A change of shader or parent above may have changed them.
    for (Group& group : MakeGroups(properties))
    {
        const std::string label(group.category);
        if (!editorui::SectionHeader(label.c_str(), editorui::Icon::Sliders))
        {
            continue;
        }
        for (const PropertyAddress& address : group.rows)
        {
            if (PropertyTree::DrawProperty(context, Handle(*m_document, address)) > 0
                && address.m_component == "Textures")
            {
                DrawSampling(context, *m_document, address);
            }
        }
    }
}

PreviewFrame MaterialEditor::GetPreviewFrame() const
{
    return m_viewport.MakeFrame(m_stage, m_asset.m_value);
}

void MaterialEditor::OnAssetsChanged()
{
    std::string error;
    if (m_document->IsModified() || !m_document->Reload(error))
    {
        m_document->RefreshInheritance();
    }
    const AssetCatalogEntry* const entry = m_context.m_catalog.Find(m_asset);
    if (entry != nullptr && entry->m_isCooked && m_isWaitingForCook && IsCooked())
    {
        m_isWaitingForCook = false;
    }
    Sync();
}

bool MaterialEditor::HasDrafts() const noexcept
{
    return m_document->IsModified() || m_isWaitingForCook;
}

bool MaterialEditor::HasUnappliedChanges() const
{
    return m_document->IsModified();
}

bool MaterialEditor::ApplyChanges()
{
    if (!HasUnappliedChanges())
    {
        return true;
    }
    m_document->GetSession().Finish();
    std::string error;
    if (!m_document->Save(error))
    {
        m_context.m_toasts.Show(editorui::MessageSeverity::Error, "Save failed", error);
        return false;
    }
    // The draft stays until the cooked file arrives, with every value in it.
    m_isWaitingForCook = true;
    Sync();
    m_live->Commit();
    if (m_context.m_cook)
    {
        m_context.m_cook();
    }
    m_context.m_toasts.Show(editorui::MessageSeverity::Success, "Saved the " + m_name);
    return true;
}

void MaterialEditor::DiscardChanges()
{
    std::string error;
    if (!m_document->Reload(error))
    {
        m_context.m_toasts.Show(editorui::MessageSeverity::Error, "Cannot revert", error);
    }
    Sync();
}

void MaterialEditor::Undo()
{
    m_document->GetSession().Finish();
    static_cast<void>(m_document->GetHistory().Undo());
}

void MaterialEditor::Redo()
{
    m_document->GetSession().Finish();
    static_cast<void>(m_document->GetHistory().Redo());
}

void MaterialEditor::EndFrame()
{
    m_document->GetSession().EndFrame();
    Sync();
}

} // namespace reality::editor
