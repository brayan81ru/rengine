#include <RealityEditor/MaterialGraph/MaterialGraphEditor.h>

#include "../Assets/MaterialTextureReferences.h"

#include <RealityAssetMeta/Material/MaterialResolver.h>
#include <RealityAssetMeta/Material/MaterialWriter.h>
#include <RealityAssetMeta/MaterialGraph/MaterialGraphCompiler.h>
#include <RealityAssetMeta/MaterialGraph/MaterialGraphEdits.h>
#include <RealityAssetMeta/MaterialGraph/MaterialNodeLibrary.h>
#include <RealityCore/Assets/MaterialView.h>
#include <RealityCore/CVar/CVar.h>
#include <RealityCore/Material/MaterialShaderRegistry.h>
#include <RealityCore/Material/ShaderBaseDesc.h>
#include <RealityCore/NodeGraph/NodeMetadata.h>
#include <RealityCore/NodeGraph/NodeType.h>
#include <RealityCore/Platform/FileSystem.h>
#include <RealityCore/Platform/Paths.h>
#include <RealityEditor/Assets/AssetCatalog.h>
#include <RealityEditor/Assets/AssetDrag.h>
#include <RealityEditor/Assets/AssetDragPayload.h>
#include <RealityEditor/Assets/AssetPicker.h>
#include <RealityEditor/Documents/AssetDocumentArea.h>
#include <RealityEditor/Documents/AssetDocumentContext.h>
#include <RealityEditor/Inspector/InspectorContext.h>
#include <RealityEditor/Inspector/PropertyTree.h>
#include <RealityEditor/MaterialGraph/MaterialGraphCodeView.h>
#include <RealityEditor/MaterialGraph/MaterialGraphDocument.h>
#include <RealityEditor/Material/MaterialLivePreview.h>
#include <RealityEditor/NodeGraph/GraphFragment.h>
#include <RealityEditor/NodeGraph/NodeGraphOperations.h>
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
#include <RealityEditorUI/Widgets/Section.h>

#include <imgui.h>

#include <algorithm>
#include <utility>
#include <variant>

namespace reality::editor
{
namespace
{

using assetmeta::MaterialGraphCompiler;
using assetmeta::MaterialGraphDiagnostic;
using assetmeta::MaterialGraphEdits;
using assetmeta::MaterialGraphSource;
using assetmeta::MaterialNodeLibrary;

core::CVar<float> CVarCompileDelay("sys.Editor.MaterialGraph.CompileDelay", 0.3f,
                                   "Seconds without changes of the code of a material graph before it is compiled.",
                                   core::CVarFlags::None, {.m_min = 0.0, .m_max = 10.0, .m_unit = "s"});

std::string_view TextOf(const core::Metadata& metadata, std::string_view key) noexcept
{
    const auto found = metadata.find(key);
    const std::string* const text = found == metadata.end() ? nullptr : std::get_if<std::string>(&found->second);
    return text != nullptr ? std::string_view(*text) : std::string_view();
}

} // namespace

std::unique_ptr<IAssetDocument> MaterialGraphEditor::Open(AssetDocumentContext& context,
                                                          const AssetCatalogEntry& entry,
                                                          const assetmeta::MaterialNodeLibrary& library,
                                                          GraphFragment& clipboard, GraphShaderJobDesc job,
                                                          std::vector<std::string>& errors)
{
    auto document = MaterialGraphDocument::Open(entry, context.m_catalog, library, context.m_shaders, errors);
    if (!document)
    {
        return nullptr;
    }
    return std::unique_ptr<IAssetDocument>(
        new MaterialGraphEditor(context, entry, std::move(document), clipboard, std::move(job)));
}

MaterialGraphEditor::MaterialGraphEditor(AssetDocumentContext& context, const AssetCatalogEntry& entry,
                                         std::unique_ptr<MaterialGraphDocument> document, GraphFragment& clipboard,
                                         GraphShaderJobDesc job)
    : m_context(context)
    , m_asset(entry.m_id)
    , m_name("material graph " + entry.m_name)
    , m_document(std::move(document))
    , m_canvas(*m_document, m_document->GetNodeProperties(), clipboard)
    , m_job(std::move(job))
    , m_live(std::make_unique<MaterialLivePreview>(context.m_session.GetExtractor(), entry.m_id))
    , m_viewport(context.m_images, context.m_input)
{
    m_canvas.SetDropTarget([this](const glm::vec2& position) { AcceptDrop(position); });
    m_canvas.SetNodeMenu([this](core::NodeId node) {
        const core::GraphNode* const found = m_document->GetContent().m_graph.FindNode(node);
        if (found == nullptr || !found->m_type->m_name.starts_with("Constant.")
            || !ImGui::MenuItem("Convert to Parameter"))
        {
            return;
        }
        std::string name;
        static_cast<void>(m_document->Edit("Convert to Parameter", [node, &name](MaterialGraphSource& source) {
            name = MaterialGraphEdits::Promote(source, node, "Parameter");
            return !name.empty();
        }));
        for (const core::GraphNode& added : m_document->GetContent().m_graph.GetNodes())
        {
            if (!name.empty() && MaterialNodeLibrary::IsParameter(*added.m_type)
                && m_document->GetSubtitle(added.m_id) == name)
            {
                m_canvas.Select(added.m_id);
            }
        }
    });
    m_stage.ShowMaterial(m_asset);
    m_viewport.FrameAsset(m_stage.GetBounds());
}

MaterialGraphEditor::~MaterialGraphEditor() = default;

void MaterialGraphEditor::Sync(float seconds)
{
    if (auto result = m_job.Update(); result && result->m_request == m_request)
    {
        m_shaderDiagnostics = std::move(result->m_diagnostics);
        if (result->m_shader)
        {
            m_shader = std::move(result->m_shader);
            m_shaderCode = m_requestedCode;
            ++m_shaderVersion;
        }
    }
    if (const auto& compiled = m_document->GetCompiled())
    {
        const std::string& code = compiled->m_shader.m_shader; // The hash of the HLSL.
        if (code != m_waitingCode)
        {
            m_waitingCode = code;
            m_secondsUntilCompile = std::max(CVarCompileDelay.Get(), 0.0f);
        }
        else
        {
            m_secondsUntilCompile -= seconds;
        }
        if (m_secondsUntilCompile <= 0.0f && code != m_shaderCode && code != m_requestedCode)
        {
            m_requestedCode = code;
            m_request = m_job.Request(m_document->GetText(), m_document->GetMaterialPath());
            m_shaderDiagnostics.clear();
        }
    }
    ShowResult();
}

// The graph with the shader that there is, which may be of an older code while the new one compiles.
std::optional<assetmeta::MaterialDescription> MaterialGraphEditor::Describe()
{
    if (!m_shader || !m_document->GetDescription())
    {
        return std::nullopt;
    }
    const core::MaterialShaderDesc& shader = *m_shader->m_desc;
    assetmeta::MaterialSource material =
        MaterialGraphCompiler::MakeMaterial(m_document->GetSource(), m_document->GetMaterialPath());
    std::erase_if(material.m_parameters, [&shader](const assetmeta::MaterialSourceParameter& value) {
        return std::ranges::none_of(shader.m_parameters, [&value](const core::MaterialParameterDesc& desc) {
            return desc.m_name == value.m_name && static_cast<std::uint32_t>(desc.m_type) == value.m_count;
        });
    });
    for (const core::MaterialParameterDesc& desc : shader.m_parameters)
    {
        if (std::ranges::find(material.m_parameters, desc.m_name, &assetmeta::MaterialSourceParameter::m_name)
            == material.m_parameters.end())
        {
            material.m_parameters.push_back(
                {desc.m_name, desc.m_defaultValue, static_cast<std::uint32_t>(desc.m_type)});
        }
    }
    std::erase_if(material.m_textures, [&shader](const assetmeta::MaterialSourceTexture& value) {
        return std::ranges::find(shader.m_textures, value.m_name, &core::MaterialTextureDesc::m_name)
            == shader.m_textures.end();
    });
    std::vector<std::string> errors;
    auto description = assetmeta::MaterialResolver::Resolve(
        material, std::nullopt, shader,
        [this](std::string_view path, core::MaterialTextureUsage usage) {
            return m_document->FindTexture(path, usage);
        },
        errors);
    if (description)
    {
        // A texture that is not cooked yet is left out until it is.
        std::erase_if(description->m_textures, [this](const assetmeta::MaterialDescription::Texture& texture) {
            const AssetCatalogEntry* const found = m_context.m_catalog.Find(texture.m_texture);
            return found == nullptr || !found->m_isCooked;
        });
    }
    return description;
}

// What the engine draws: the cooked file, or the graph as it is edited.
void MaterialGraphEditor::ShowResult()
{
    const AssetCatalogEntry* const entry = m_context.m_catalog.Find(m_asset);
    if (!m_document->IsModified() && !m_isWaitingForCook && entry != nullptr && entry->m_isCooked
        && !m_document->IsEditing() && !m_document->GetSession().IsEditing())
    {
        m_live->Stop();
        m_isShown = false;
        return;
    }
    const std::uint64_t state = m_document->GetHistory().GetStateId();
    const bool isEditing = m_document->IsEditing() || m_document->GetSession().IsEditing();
    if (m_isShown && !isEditing && state == m_shownState && m_shaderVersion == m_shownVersion)
    {
        return; // Without an allocation in each frame.
    }
    if (const auto description = Describe())
    {
        m_live->Show(*description, &*m_shader);
        m_isShown = !isEditing;
        m_shownState = state;
        m_shownVersion = m_shaderVersion;
    }
}

bool MaterialGraphEditor::IsCooked()
{
    const AssetCatalogEntry* const entry = m_context.m_catalog.Find(m_asset);
    const auto description = Describe();
    if (entry == nullptr || !entry->m_isCooked || !description)
    {
        return false;
    }
    const auto relative = core::Paths::FromUtf8(entry->m_cookedPath);
    const auto bytes = relative
        ? core::FileSystem::ReadBinary(m_context.m_catalog.GetDesc().m_cookedDirectory / *relative)
        : std::nullopt;
    core::MaterialView view;
    std::string error;
    if (!bytes || core::MaterialView::Open(*bytes, view) != core::AssetReadResult::Success)
    {
        return false;
    }
    const auto cooked = core::GeneratedMaterialShader::Read(view, m_context.m_shaders, error);
    return cooked && cooked->m_desc->m_shader == m_shader->m_desc->m_shader
        && assetmeta::MaterialWriter::Read(view) == *description;
}

void MaterialGraphEditor::Draw(const AssetDocumentArea& area)
{
    Sync(area.m_seconds);
    const editorui::EditorTheme& theme = editorui::EditorTheme::Get();
    const float scale = theme.GetScale();

    // What is wrong, on its node.
    m_notes.clear();
    const auto addNotes = [this](const std::vector<MaterialGraphDiagnostic>& diagnostics) {
        for (const MaterialGraphDiagnostic& diagnostic : diagnostics)
        {
            if (diagnostic.m_node)
            {
                m_notes.push_back({diagnostic.m_node,
                                   diagnostic.m_severity == MaterialGraphDiagnostic::Severity::Error,
                                   diagnostic.m_message});
            }
        }
    };
    addNotes(m_document->GetDiagnostics());
    addNotes(m_shaderDiagnostics);

    const InspectorContext inspector{.registry = m_context.m_inspectors,
                                     .session = m_document->GetSession(),
                                     .assets = &m_context.m_picker};
    const bool hasPreview = m_isPreviewVisible && !m_canvas.IsFocusMode();
    m_canvas.Draw({.area = area.m_rect,
                   .notes = m_notes,
                   .inspector = &inspector,
                   .isInputBlocked = area.m_isInputBlocked,
                   .coveredWidth = hasPreview
                       ? (m_previewWidth > 0.0f ? m_previewWidth : 300.0f * scale)
                       : 0.0f});

    if (m_canvas.IsFocusMode())
    {
        return;
    }
    // The preview, over the top left corner of the canvas.
    const float margin = 8.0f * scale;
    const float bar = ImGui::GetFrameHeight() + ImGui::GetStyle().ItemSpacing.x;
    ImGui::SetCursorScreenPos(ImVec2(area.m_rect.position.x + area.m_rect.size.x - 90.0f * scale,
                                     area.m_rect.position.y + margin * 0.5f));
    ImGui::Checkbox("Preview", &m_isPreviewVisible);
    if (!m_isPreviewVisible)
    {
        return;
    }
    const ImVec2 position(area.m_rect.position.x + margin, area.m_rect.position.y + bar + margin);
    const ImVec2 limit(std::max(area.m_rect.size.x - 2.0f * margin, 1.0f),
                       std::max(area.m_rect.size.y - bar - 2.0f * margin, 1.0f));
    if (m_previewWidth <= 0.0f)
    {
        m_previewWidth = 300.0f * scale;
        m_previewHeight = 300.0f * scale;
    }
    ImGui::SetCursorScreenPos(position);
    ImGui::SetNextWindowSizeConstraints(ImVec2(std::min(180.0f * scale, limit.x), std::min(160.0f * scale, limit.y)),
                                        limit);
    ImGui::PushStyleColor(ImGuiCol_ChildBg, theme.GetPalette().panelBg);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0.0f, 0.0f));
    if (ImGui::BeginChild("##GraphPreview", ImVec2(m_previewWidth, m_previewHeight),
                          ImGuiChildFlags_Borders | ImGuiChildFlags_ResizeX | ImGuiChildFlags_ResizeY,
                          ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse))
    {
        const ImVec2 origin = ImGui::GetCursorScreenPos();
        const ImVec2 size = ImGui::GetWindowSize();
        m_stage.Update();
        const bool isCompiling = m_job.IsBusy();
        const AssetCatalogEntry* const entry = m_context.m_catalog.Find(m_asset);
        const bool isCookedShown = entry != nullptr && entry->m_isCooked;
        const std::string_view message = isCompiling          ? std::string_view("Compiling...")
            : !m_shader && !isCookedShown                     ? std::string_view("No material yet")
            : m_context.m_session.GetPendingAssets() > 0      ? std::string_view("Loading...")
                                                              : std::string_view();
        // Inside of the border and of the grip.
        m_viewport.Draw(m_stage, {.area = {{origin.x, origin.y}, {size.x - 6.0f * scale, size.y - 6.0f * scale}},
                                  .seconds = area.m_seconds,
                                  .isResizing = area.m_isResizing,
                                  .isInputBlocked = area.m_isInputBlocked,
                                  .message = message,
                                  .isCompact = true});
    }
    const ImVec2 size = ImGui::GetWindowSize();
    m_previewWidth = size.x;
    m_previewHeight = size.y;
    ImGui::EndChild();
    ImGui::PopStyleVar();
    ImGui::PopStyleColor();
}

void MaterialGraphEditor::DrawNodeDetails(const InspectorContext& context)
{
    const core::NodeId active = m_canvas.GetSelection().GetActive();
    const core::GraphNode* const node = m_document->GetContent().m_graph.FindNode(active);
    if (node == nullptr)
    {
        editorui::MutedText("Select a node to edit its values.");
        return;
    }
    const core::NodeType& type = *node->m_type;
    ImGui::PushID(static_cast<int>(active.m_value));
    {
        const editorui::FontScope font(editorui::FontRole::Strong);
        const std::string_view name = TextOf(type.m_metadata, core::NodeMetadata::kDisplayName);
        ImGui::TextUnformatted(name.data(), name.data() + name.size());
    }
    const std::string_view tooltip = TextOf(type.m_metadata, core::NodeMetadata::kTooltip);
    editorui::MutedText(std::string(tooltip).c_str());

    const bool isParameter = MaterialNodeLibrary::IsParameter(type);
    if (isParameter || MaterialNodeLibrary::IsTexture(type))
    {
        // Which entry of the list it reads, and the values of that entry.
        std::vector<std::string> names;
        for (const auto& parameter : m_document->GetSource().m_parameters)
        {
            if (isParameter && type.m_name.ends_with(std::to_string(static_cast<int>(parameter.m_desc.m_type)))
                && parameter.m_desc.m_type != core::MaterialParameterType::Float)
            {
                names.push_back(parameter.m_desc.m_name);
            }
            else if (isParameter && type.m_name == "Parameter.Float"
                     && parameter.m_desc.m_type == core::MaterialParameterType::Float)
            {
                names.push_back(parameter.m_desc.m_name);
            }
        }
        for (const auto& texture : m_document->GetSource().m_textures)
        {
            const std::string_view variant = std::string_view(type.m_name).substr(type.m_name.find('.') + 1);
            const std::string_view usage = texture.m_usage == core::MaterialTextureUsage::Normal ? "Normal"
                : texture.m_usage == core::MaterialTextureUsage::Data                            ? "Data"
                                                                                                 : "Color";
            if (!isParameter && variant == usage)
            {
                names.push_back(texture.m_source.m_name);
            }
        }
        std::vector<const char*> items;
        for (const std::string& name : names)
        {
            items.push_back(name.c_str());
        }
        const std::string current = m_document->GetSubtitle(active);
        std::optional<std::size_t> selected;
        if (const auto found = std::ranges::find(names, current); found != names.end())
        {
            selected = static_cast<std::size_t>(found - names.begin());
        }
        editorui::PropertyRow row({.label = isParameter ? "Parameter" : "Texture", .tooltip = "Which one it reads."});
        const editorui::EditResult result = editorui::ComboField("##Value", selected, items);
        static_cast<void>(row.End());
        const std::uint32_t property = *type.FindProperty(MaterialNodeLibrary::kNameProperty);
        if (result.changed && selected && *selected < names.size())
        {
            static_cast<void>(m_document->Edit(
                "Choose " + names[*selected], [active, property, &names, &selected](MaterialGraphSource& source) {
                    return source.m_content.m_graph.SetProperty(active, property, names[*selected])
                        == core::GraphEditResult::Success;
                }));
        }
        for (PropertyAddress& address : m_document->GetProperties().GetFields(m_document->GetSubtitle(active)))
        {
            PropertyTree::DrawProperty(
                context, PropertyHandle(m_document->GetProperties(), {PropertyObject{}}, std::move(address)));
        }
    }
    else
    {
        NodePropertySource& properties = m_document->GetNodeProperties();
        std::vector<PropertyAddress> addresses = properties.GetProperties(active);
        std::vector<PropertyAddress> inputs = properties.GetInputs(active);
        addresses.insert(addresses.end(), inputs.begin(), inputs.end());
        for (PropertyAddress& address : addresses)
        {
            PropertyTree::DrawProperty(context,
                                       PropertyHandle(properties, {PropertyObject{active.m_value}}, std::move(address)));
        }
    }
    ImGui::PopID();
}

void MaterialGraphEditor::DrawMaterialDetails(const InspectorContext& context)
{
    const auto handle = [this](const char* path) {
        return PropertyHandle(m_document->GetProperties(), {PropertyObject{}}, {"Material", path});
    };
    const std::vector<const core::ShaderBaseDesc*> bases = m_context.m_shaders.GetShaderBases();
    std::vector<const char*> names;
    std::optional<std::size_t> selected;
    for (std::size_t i = 0; i < bases.size(); ++i)
    {
        names.push_back(bases[i]->m_name.c_str());
        for (const core::GraphNode& node : m_document->GetContent().m_graph.GetNodes())
        {
            if (MaterialNodeLibrary::GetShaderBase(*node.m_type) == std::string_view(bases[i]->m_name))
            {
                selected = i;
            }
        }
    }
    editorui::PropertyRow row({.label = "Shader Base", .tooltip = "How the surface is lit: the output node."});
    const editorui::EditResult result = editorui::ComboField("##Value", selected, names);
    static_cast<void>(row.End());
    if (result.changed && selected && *selected < bases.size())
    {
        static_cast<void>(m_document->Edit("Change Shader Base", [&](MaterialGraphSource& source) {
            return MaterialGraphEdits::SetShaderBase(source, bases[*selected]->m_name);
        }));
    }
    PropertyTree::DrawProperty(context, handle("BlendMode"));
    PropertyTree::DrawProperty(context, handle("TwoSided"));
    if (m_document->GetSource().m_blendMode == core::MaterialBlendMode::Masked)
    {
        PropertyTree::DrawProperty(context, handle("AlphaCutoff"));
    }
    if (editorui::Button("Frame Preview"))
    {
        m_viewport.FrameAsset(m_stage.GetBounds());
    }
}

void MaterialGraphEditor::DrawErrors()
{
    const editorui::EditorPalette& palette = editorui::EditorTheme::Get().GetPalette();
    int index = 0;
    core::NodeId reveal{};
    const auto draw = [&](const std::vector<MaterialGraphDiagnostic>& diagnostics) {
        for (const MaterialGraphDiagnostic& diagnostic : diagnostics)
        {
            ImGui::PushID(index++);
            ImGui::PushStyleColor(ImGuiCol_Text, diagnostic.m_severity == MaterialGraphDiagnostic::Severity::Error
                                                     ? palette.error
                                                     : palette.warning);
            ImGui::PushTextWrapPos(0.0f);
            ImGui::TextUnformatted(diagnostic.m_message.c_str());
            ImGui::PopTextWrapPos();
            ImGui::PopStyleColor();
            if (diagnostic.m_node && ImGui::IsItemClicked())
            {
                reveal = diagnostic.m_node;
            }
            ImGui::PopID();
        }
    };
    draw(m_document->GetDiagnostics());
    draw(m_shaderDiagnostics);
    if (index == 0)
    {
        editorui::MutedText(m_job.IsBusy() ? "Compiling..." : "No errors.");
    }
    if (reveal)
    {
        m_canvas.Reveal(reveal);
    }
}

void MaterialGraphEditor::DrawDetails()
{
    const AssetCatalogEntry* const entry = m_context.m_catalog.Find(m_asset);
    if (entry == nullptr)
    {
        ImGui::TextWrapped("This asset is no longer in the project.");
        return;
    }
    editorui::Badge("Material Graph", editorui::EditorTheme::Get().GetPalette().accent);
    ImGui::SameLine();
    {
        const editorui::FontScope font(editorui::FontRole::Strong);
        ImGui::TextUnformatted(entry->m_name.c_str());
    }
    ImGui::TextDisabled("%s", entry->m_path.c_str());
    const InspectorContext context{.registry = m_context.m_inspectors,
                                   .session = m_document->GetSession(),
                                   .assets = &m_context.m_picker};
    if (editorui::SectionHeader("Node", editorui::Icon::Inspector))
    {
        DrawNodeDetails(context);
    }
    if (!m_document->GetDiagnostics().empty() || !m_shaderDiagnostics.empty())
    {
        if (editorui::SectionHeader("Errors", editorui::Icon::Warning))
        {
            DrawErrors();
        }
    }
    if (editorui::SectionHeader("Material", editorui::Icon::Material))
    {
        DrawMaterialDetails(context);
    }
    m_blackboard.Draw(*m_document, context);
    if (editorui::SectionHeader("Code", editorui::Icon::Code, false))
    {
        DrawCode();
    }
}

void MaterialGraphEditor::DrawCode()
{
    const auto& compiled = m_document->GetCompiled();
    if (!compiled)
    {
        editorui::MutedText("The graph has errors: there is no code.");
        return;
    }
    if (editorui::Button("Copy Code"))
    {
        ImGui::SetClipboardText(compiled->m_hlsl.c_str());
    }
    if (const core::NodeId clicked = MaterialGraphCodeView::Draw(*compiled, m_canvas.GetSelection().GetActive()))
    {
        m_canvas.Reveal(clicked);
    }
}

void MaterialGraphEditor::AcceptDrop(const glm::vec2& position)
{
    const ImGuiPayload* const dragged = ImGui::GetDragDropPayload();
    if (dragged != nullptr && dragged->IsDataType(MaterialGraphBlackboard::kPayload))
    {
        const std::string name(static_cast<const char*>(dragged->Data));
        if (!AssetDrag::Accept("Add node", true, MaterialGraphBlackboard::kPayload))
        {
            return;
        }
        std::string type;
        for (const auto& parameter : m_document->GetSource().m_parameters)
        {
            if (parameter.m_desc.m_name == name)
            {
                const auto count = static_cast<int>(parameter.m_desc.m_type);
                type = count == 1 ? std::string("Parameter.Float") : "Parameter.Float" + std::to_string(count);
            }
        }
        for (const auto& texture : m_document->GetSource().m_textures)
        {
            if (texture.m_source.m_name == name)
            {
                type = texture.m_usage == core::MaterialTextureUsage::Normal ? "Texture.Normal"
                    : texture.m_usage == core::MaterialTextureUsage::Data    ? "Texture.Data"
                                                                             : "Texture.Color";
            }
        }
        if (const core::NodeType* const found = m_document->GetLibrary().GetSchema().FindNodeType(type))
        {
            static_cast<void>(m_document->Edit("Add " + name, [&](MaterialGraphSource& source) {
                core::NodeGraph& graph = source.m_content.m_graph;
                const core::NodeId added = graph.AddNode(*found, position);
                const auto property = found->FindProperty(MaterialNodeLibrary::kNameProperty);
                return added && property
                    && graph.SetProperty(added, *property, name) == core::GraphEditResult::Success;
            }));
        }
        return;
    }
    const AssetDragPayload* const asset = AssetDrag::Get();
    if (asset == nullptr)
    {
        return;
    }
    const AssetCatalogEntry* const entry = m_context.m_catalog.Find(asset->m_id);
    if (asset->m_type != core::AssetType::Texture)
    {
        AssetDrag::Reject("a material graph takes textures", true);
    }
    else if (entry == nullptr || !entry->m_isCooked)
    {
        AssetDrag::Reject("it is not cooked yet", true);
    }
    else if (AssetDrag::Accept("Add a texture and its sample", true))
    {
        const std::string path = MaterialTextureReferences::FindPath(m_context.m_catalog,
                                                                     m_document->GetTexturePaths(), asset->m_id);
        const bool isNormal = entry->m_name.find("ormal") != std::string::npos;
        static_cast<void>(m_document->Edit("Add Texture", [&](MaterialGraphSource& source) {
            return !path.empty()
                && !MaterialGraphEdits::AddTexture(source, path,
                                                   isNormal ? core::MaterialTextureUsage::Normal
                                                            : core::MaterialTextureUsage::Color,
                                                   position)
                        .empty();
        }));
    }
}

PreviewFrame MaterialGraphEditor::GetPreviewFrame() const
{
    return m_isPreviewVisible && !m_canvas.IsFocusMode() ? m_viewport.MakeFrame(m_stage, m_asset.m_value) : PreviewFrame{};
}

void MaterialGraphEditor::OnAssetsChanged()
{
    std::string error;
    if (!m_document->IsModified() && !m_document->IsEditing() && m_document->HasChangedOnDisk()
        && !m_document->Reload(error))
    {
        m_context.m_toasts.Show(editorui::MessageSeverity::Error, "Cannot read " + m_name, error);
    }
    m_document->OnAssetsChanged();
    m_isShown = false;
    if (m_isWaitingForCook && IsCooked())
    {
        m_isWaitingForCook = false;
    }
    ShowResult();
}

bool MaterialGraphEditor::HasDrafts() const noexcept
{
    return m_document->IsModified() || m_isWaitingForCook;
}

bool MaterialGraphEditor::HasUnappliedChanges() const
{
    return m_document->IsModified();
}

bool MaterialGraphEditor::ApplyChanges()
{
    if (!HasUnappliedChanges())
    {
        return true;
    }
    m_canvas.Cancel();
    std::string error;
    if (!m_document->Save(error))
    {
        m_context.m_toasts.Show(editorui::MessageSeverity::Error, "Save failed", error);
        return false;
    }
    // The draft stays until the cooked file arrives, with every value in it.
    m_isWaitingForCook = true;
    ShowResult();
    m_live->Commit();
    if (m_context.m_cook)
    {
        m_context.m_cook();
    }
    m_context.m_toasts.Show(editorui::MessageSeverity::Success, "Saved the " + m_name);
    return true;
}

void MaterialGraphEditor::DiscardChanges()
{
    m_canvas.Cancel();
    std::string error;
    if (!m_document->Reload(error))
    {
        m_context.m_toasts.Show(editorui::MessageSeverity::Error, "Cannot revert", error);
    }
    m_isShown = false;
    ShowResult();
}

void MaterialGraphEditor::Undo()
{
    m_canvas.Cancel();
    m_document->GetSession().Finish();
    static_cast<void>(m_document->GetHistory().Undo());
}

void MaterialGraphEditor::Redo()
{
    m_canvas.Cancel();
    m_document->GetSession().Finish();
    static_cast<void>(m_document->GetHistory().Redo());
}

void MaterialGraphEditor::EndFrame()
{
    m_document->GetSession().EndFrame();
    Sync(0.0f);
}

} // namespace reality::editor
