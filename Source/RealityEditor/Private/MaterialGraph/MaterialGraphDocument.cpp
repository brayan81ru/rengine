#include <RealityEditor/MaterialGraph/MaterialGraphDocument.h>

#include "../Assets/MaterialTextureReferences.h"

#include <RealityAssetMeta/Material/MaterialResolver.h>
#include <RealityAssetMeta/MaterialGraph/MaterialGraphCompiler.h>
#include <RealityAssetMeta/MaterialGraph/MaterialGraphEdits.h>
#include <RealityAssetMeta/MaterialGraph/MaterialGraphFile.h>
#include <RealityAssetMeta/MaterialGraph/MaterialNodeLibrary.h>
#include <RealityCore/CurveParams/CurveParamTypes.h>
#include <RealityCore/Material/MaterialShaderRegistry.h>
#include <RealityCore/NodeGraph/NodeType.h>
#include <RealityCore/Reflection/EnumBuilder.h>
#include <RealityCore/Reflection/PropertyMetadata.h>
#include <RealityCore/Reflection/TypeBuilder.h>
#include <RealityEditor/Assets/AssetCatalog.h>
#include <RealityEditor/Commands/ValueChangeCommand.h>

#include <algorithm>
#include <utility>
#include <variant>

namespace reality::editor
{
namespace
{

// What the copied nodes read.
struct FragmentData
{
    std::vector<assetmeta::MaterialGraphParameter> m_parameters{};
    std::vector<assetmeta::MaterialGraphTexture> m_textures{};
};

} // namespace

using assetmeta::MaterialGraphCompiler;
using assetmeta::MaterialGraphDiagnostic;
using assetmeta::MaterialGraphFile;
using assetmeta::MaterialGraphSource;
using assetmeta::MaterialNodeLibrary;

MaterialGraphDocument::MaterialGraphDocument(AssetCatalogEntry entry, const AssetCatalog& catalog,
                                             const assetmeta::MaterialNodeLibrary& library,
                                             const core::MaterialShaderRegistry& shaders)
    : m_entry(std::move(entry))
    , m_catalog(catalog)
    , m_library(library)
    , m_shaders(shaders)
    , m_file(m_entry.m_file)
    , m_source(library.GetSchema())
    , m_properties(m_types, m_source,
                   [this](core::AssetId id) { return MaterialTextureReferences::FindPath(m_catalog, m_texturePaths, id); })
    , m_nodeProperties(m_types, m_source.m_content)
{
    core::TypeBuilder<core::AssetId>(m_types, "AssetId").Property<&core::AssetId::m_value>("Value");
    core::EnumBuilder<core::MaterialBlendMode>(m_types, "MaterialBlendMode")
        .Value("Opaque", core::MaterialBlendMode::Opaque)
        .Value("Masked", core::MaterialBlendMode::Masked)
        .Value("Blend", core::MaterialBlendMode::Blend);
    core::EnumBuilder<core::MaterialAddressMode>(m_types, "MaterialAddressMode")
        .Value("Repeat", core::MaterialAddressMode::Repeat)
        .Value("Mirrored Repeat", core::MaterialAddressMode::MirroredRepeat)
        .Value("Clamp To Edge", core::MaterialAddressMode::ClampToEdge);
    core::EnumBuilder<core::MaterialFilter>(m_types, "MaterialFilter")
        .Value("Linear", core::MaterialFilter::Linear)
        .Value("Nearest", core::MaterialFilter::Nearest);
    core::CurveParamTypes::Register(m_types); // For the curves and gradients of nodes.
    m_types.Freeze();
}

std::unique_ptr<MaterialGraphDocument> MaterialGraphDocument::Open(const AssetCatalogEntry& entry,
                                                                   const AssetCatalog& catalog,
                                                                   const assetmeta::MaterialNodeLibrary& library,
                                                                   const core::MaterialShaderRegistry& shaders,
                                                                   std::vector<std::string>& errors)
{
    std::unique_ptr<MaterialGraphDocument> document(new MaterialGraphDocument(entry, catalog, library, shaders));
    std::string error;
    if (!document->Reload(error))
    {
        errors.push_back(std::move(error));
        return nullptr;
    }
    return document;
}

core::AnnotatedGraph& MaterialGraphDocument::BeginEdit(std::string label)
{
    REALITY_ASSERT(!m_before);
    m_session.Finish();
    m_before = m_source;
    m_label = std::move(label);
    return m_source.m_content;
}

void MaterialGraphDocument::CommitEdit()
{
    if (!m_before)
    {
        return;
    }
    NameNodes(*m_before);
    MaterialGraphSource before = std::move(*m_before);
    m_before.reset();
    m_isStale = true;
    const std::string text = MaterialGraphFile::Write(before);
    if (text != MaterialGraphFile::Write(m_source))
    {
        m_history.Push(m_label, std::make_unique<ValueChangeCommand<MaterialGraphSource>>(m_source, std::move(before),
                                                                                         text.size()));
    }
}

void MaterialGraphDocument::CancelEdit()
{
    if (m_before)
    {
        m_source = std::move(*m_before);
        m_before.reset();
        m_isStale = true;
    }
}

bool MaterialGraphDocument::Edit(std::string label, const std::function<bool(MaterialGraphSource& source)>& edit)
{
    static_cast<void>(BeginEdit(std::move(label)));
    if (!edit(m_source))
    {
        CancelEdit();
        return false;
    }
    CommitEdit();
    return true;
}

// A node that reads a list and names nothing gets an entry of its own. A parameter that only one node reads follows the
// type of that node, as after a change of variant.
void MaterialGraphDocument::NameNodes(const MaterialGraphSource& before)
{
    core::NodeGraph& graph = m_source.m_content.m_graph;
    std::vector<core::NodeId> nodes;
    for (const core::GraphNode& node : graph.GetNodes())
    {
        nodes.push_back(node.m_id);
    }
    for (const core::NodeId id : nodes)
    {
        const core::GraphNode& node = *graph.FindNode(id);
        const bool isParameter = MaterialNodeLibrary::IsParameter(*node.m_type);
        if (!isParameter && !MaterialNodeLibrary::IsTexture(*node.m_type))
        {
            continue;
        }
        const std::uint32_t property = *node.m_type->FindProperty(MaterialNodeLibrary::kNameProperty);
        const std::string name = std::get<std::string>(node.m_properties[property]);
        const std::string_view variant = std::string_view(node.m_type->m_name)
                                             .substr(node.m_type->m_name.find('.') + 1);
        // A new node, such as one pasted from another graph, gets the entry that it names.
        const bool isNew = before.m_content.m_graph.FindNode(id) == nullptr;
        const bool isListed = isParameter
            ? std::ranges::any_of(m_source.m_parameters,
                                  [&name](const auto& entry) { return entry.m_desc.m_name == name; })
            : std::ranges::any_of(m_source.m_textures,
                                  [&name](const auto& entry) { return entry.m_source.m_name == name; });
        const bool isMissing = name.empty() || (isNew && !isListed);
        if (isParameter)
        {
            const auto type = variant == MaterialNodeLibrary::kFloat2 ? core::MaterialParameterType::Float2
                : variant == MaterialNodeLibrary::kFloat3             ? core::MaterialParameterType::Float3
                : variant == MaterialNodeLibrary::kFloat4             ? core::MaterialParameterType::Float4
                                                                      : core::MaterialParameterType::Float;
            if (isMissing)
            {
                assetmeta::MaterialGraphParameter parameter;
                parameter.m_desc.m_name =
                    name.empty() ? assetmeta::MaterialGraphEdits::MakeUniqueName(m_source, "Parameter") : name;
                parameter.m_desc.m_type = type;
                if (type == core::MaterialParameterType::Float4)
                {
                    parameter.m_desc.m_defaultValue = {1.0f, 1.0f, 1.0f, 1.0f};
                    parameter.m_desc.m_metadata.emplace(std::string(core::PropertyMetadata::kColor), true);
                }
                m_source.m_parameters.push_back(parameter);
                graph.SetProperty(id, property, parameter.m_desc.m_name);
                continue;
            }
            const auto readers = std::ranges::count_if(graph.GetNodes(), [&](const core::GraphNode& other) {
                return MaterialNodeLibrary::IsParameter(*other.m_type)
                    && std::get<std::string>(
                           other.m_properties[*other.m_type->FindProperty(MaterialNodeLibrary::kNameProperty)])
                        == name;
            });
            for (assetmeta::MaterialGraphParameter& parameter : m_source.m_parameters)
            {
                if (readers == 1 && parameter.m_desc.m_name == name && parameter.m_desc.m_type != type)
                {
                    parameter.m_desc.m_type = type;
                    for (auto i = static_cast<std::size_t>(type); i < 4; ++i)
                    {
                        parameter.m_desc.m_defaultValue[i] = 0.0f;
                    }
                }
            }
        }
        else if (isMissing)
        {
            assetmeta::MaterialGraphTexture texture;
            texture.m_usage = variant == "Normal" ? core::MaterialTextureUsage::Normal
                : variant == "Data"               ? core::MaterialTextureUsage::Data
                                                  : core::MaterialTextureUsage::Color;
            texture.m_source.m_name =
                name.empty() ? assetmeta::MaterialGraphEdits::MakeUniqueName(m_source, "Texture") : name;
            m_source.m_textures.push_back(texture);
            graph.SetProperty(id, property, texture.m_source.m_name);
        }
    }
}

bool MaterialGraphDocument::IsUnique(const core::NodeType& type) const noexcept
{
    return MaterialNodeLibrary::GetShaderBase(type).has_value();
}

std::any MaterialGraphDocument::CopyData(std::span<const core::GraphNode> nodes) const
{
    FragmentData data;
    for (const core::GraphNode& node : nodes)
    {
        const bool isParameter = MaterialNodeLibrary::IsParameter(*node.m_type);
        if (!isParameter && !MaterialNodeLibrary::IsTexture(*node.m_type))
        {
            continue;
        }
        const std::string& name = std::get<std::string>(
            node.m_properties[*node.m_type->FindProperty(MaterialNodeLibrary::kNameProperty)]);
        for (const assetmeta::MaterialGraphParameter& parameter : m_source.m_parameters)
        {
            if (isParameter && parameter.m_desc.m_name == name)
            {
                data.m_parameters.push_back(parameter);
            }
        }
        for (const assetmeta::MaterialGraphTexture& texture : m_source.m_textures)
        {
            if (!isParameter && texture.m_source.m_name == name)
            {
                data.m_textures.push_back(texture);
            }
        }
    }
    return data;
}

// Only what is not here: an entry of the same name is the one that the pasted nodes read.
void MaterialGraphDocument::PasteData(const std::any& data)
{
    const FragmentData* const copied = std::any_cast<FragmentData>(&data);
    if (copied == nullptr)
    {
        return;
    }
    const auto isTaken = [this](const std::string& name) {
        return std::ranges::any_of(m_source.m_parameters,
                                   [&name](const auto& entry) { return entry.m_desc.m_name == name; })
            || std::ranges::any_of(m_source.m_textures,
                                   [&name](const auto& entry) { return entry.m_source.m_name == name; });
    };
    for (const assetmeta::MaterialGraphParameter& parameter : copied->m_parameters)
    {
        if (!isTaken(parameter.m_desc.m_name))
        {
            m_source.m_parameters.push_back(parameter);
        }
    }
    for (const assetmeta::MaterialGraphTexture& texture : copied->m_textures)
    {
        if (!isTaken(texture.m_source.m_name))
        {
            m_source.m_textures.push_back(texture);
        }
    }
}

std::string MaterialGraphDocument::GetSubtitle(core::NodeId node) const
{
    const core::GraphNode* const found = m_source.m_content.m_graph.FindNode(node);
    if (found == nullptr
        || (!MaterialNodeLibrary::IsParameter(*found->m_type) && !MaterialNodeLibrary::IsTexture(*found->m_type)))
    {
        return {};
    }
    return std::get<std::string>(
        found->m_properties[*found->m_type->FindProperty(MaterialNodeLibrary::kNameProperty)]);
}

std::optional<core::AssetId> MaterialGraphDocument::FindTexture(std::string_view path,
                                                                core::MaterialTextureUsage usage)
{
    const auto id = MaterialTextureReferences::FindId(m_catalog, path, usage, m_isSrgb);
    if (id)
    {
        m_texturePaths.insert_or_assign(id->m_value, std::string(path));
    }
    return id;
}

void MaterialGraphDocument::Compile()
{
    const std::uint64_t state = m_history.GetStateId();
    if (!m_isStale && state == m_compiledState && !m_before && !m_session.IsEditing())
    {
        return;
    }
    // A step in progress is seen, and computed again once it ends.
    m_isStale = m_before.has_value() || m_session.IsEditing();
    m_compiledState = state;
    m_diagnostics.clear();
    m_description.reset();
    m_compiled = MaterialGraphCompiler::Compile(m_source, GetMaterialPath(), m_library, m_shaders, m_diagnostics);
    if (m_compiled)
    {
        std::vector<std::string> errors;
        m_description = assetmeta::MaterialResolver::Resolve(
            MaterialGraphCompiler::MakeMaterial(m_source, GetMaterialPath()), std::nullopt, m_compiled->m_shader,
            [this](std::string_view path, core::MaterialTextureUsage usage) { return FindTexture(path, usage); },
            errors);
        for (std::string& error : errors)
        {
            m_diagnostics.push_back({MaterialGraphDiagnostic::Severity::Error, {}, std::move(error)});
        }
    }
    std::ranges::stable_sort(m_diagnostics, [](const MaterialGraphDiagnostic& a, const MaterialGraphDiagnostic& b) {
        return a.m_severity > b.m_severity;
    });
}

const std::optional<assetmeta::CompiledMaterialGraph>& MaterialGraphDocument::GetCompiled()
{
    Compile();
    return m_compiled;
}

const std::optional<assetmeta::MaterialDescription>& MaterialGraphDocument::GetDescription()
{
    Compile();
    return m_description;
}

const std::vector<assetmeta::MaterialGraphDiagnostic>& MaterialGraphDocument::GetDiagnostics()
{
    Compile();
    return m_diagnostics;
}

std::string MaterialGraphDocument::GetText() const
{
    return MaterialGraphFile::Write(m_source);
}

std::string MaterialGraphDocument::GetMaterialPath() const
{
    return m_entry.m_cookedPath;
}

bool MaterialGraphDocument::Save(std::string& error)
{
    m_session.Finish();
    if (!m_file.Write(GetText(), error))
    {
        return false;
    }
    m_history.MarkSaved();
    return true;
}

bool MaterialGraphDocument::Reload(std::string& error)
{
    SettingsTextFile file(m_entry.m_file);
    if (!file.Read(error))
    {
        return false;
    }
    std::vector<std::string> errors;
    auto source = MaterialGraphFile::Read(file.GetText(), m_library, errors);
    if (!source)
    {
        for (const std::string& line : errors)
        {
            error += (error.empty() ? "" : "\n") + line;
        }
        return false;
    }
    m_file = std::move(file);
    m_source = std::move(*source);
    m_before.reset();
    m_history.Clear();
    m_isStale = true;
    return true;
}

} // namespace reality::editor
