#include <RealityEditor/Material/MaterialDocument.h>

#include "../Assets/MaterialTextureReferences.h"

#include <RealityAssetMeta/Material/MaterialResolver.h>
#include <RealityAssetMeta/Material/MaterialSourceFile.h>
#include <RealityAssetMeta/Material/MaterialWriter.h>
#include <RealityAssetMeta/MaterialGraph/MaterialGraphCompiler.h>
#include <RealityAssetMeta/MaterialGraph/MaterialGraphFile.h>
#include <RealityAssetMeta/MaterialGraph/MaterialNodeLibrary.h>
#include <RealityCore/Assets/MaterialView.h>
#include <RealityCore/Assets/TextureView.h>
#include <RealityCore/Material/MaterialShaderRegistry.h>
#include <RealityCore/Platform/FileSystem.h>
#include <RealityCore/Platform/Paths.h>
#include <RealityCore/Reflection/EnumBuilder.h>
#include <RealityCore/Reflection/TypeBuilder.h>
#include <RealityEditor/Assets/AssetCatalog.h>
#include <RealityEditor/Commands/IEditCommand.h>

#include <algorithm>
#include <cstddef>
#include <functional>
#include <set>
#include <string_view>
#include <utility>

namespace reality::editor
{
namespace
{

using assetmeta::MaterialDescription;
using assetmeta::MaterialResolver;
using assetmeta::MaterialSource;
using assetmeta::MaterialSourceFile;

constexpr std::size_t kMaxChain = 64; // Of parents.

std::string Join(const std::vector<std::string>& errors)
{
    std::string text;
    for (const std::string& error : errors)
    {
        text += (text.empty() ? "" : "\n") + error;
    }
    return text;
}

bool IsSource(const std::filesystem::path& file)
{
    const auto extension = file.extension();
    return extension == MaterialSourceFile::kMasterExtension || extension == MaterialSourceFile::kInstanceExtension;
}

std::optional<MaterialSource> ReadSource(const std::filesystem::path& file, std::string& error)
{
    SettingsTextFile text(file);
    if (!text.Read(error))
    {
        return std::nullopt;
    }
    std::vector<std::string> errors;
    auto source = MaterialSourceFile::Read(
        text.GetText(), file.extension() == MaterialSourceFile::kInstanceExtension, errors);
    if (!source)
    {
        error = Join(errors);
    }
    return source;
}

struct LoadedParent
{
    core::AssetId id{};
    MaterialDescription resolved{}; // As MaterialResolver takes it.
    MaterialDescription values{}; // With those of the whole chain.
    std::string name{};
    std::shared_ptr<const core::MaterialShaderDesc> graphShader{}; // Of the graph at the top of the chain.
};

// The description of the shader of a graph, with its parameters and textures in the order of the graph, which is the one
// that its instances show. nullptr: it cannot be read or has errors.
using GraphShader = std::function<std::shared_ptr<const core::MaterialShaderDesc>(const AssetCatalogEntry& entry)>;

template <class T>
void Overlay(std::vector<T>& base, const std::vector<T>& over)
{
    for (const T& item : over)
    {
        const auto found = std::ranges::find_if(base, [&item](const T& other) { return other.m_name == item.m_name; });
        if (found == base.end())
        {
            base.push_back(item);
        }
        else
        {
            *found = item;
        }
    }
}

std::optional<LoadedParent> LoadParent(const AssetCatalog& catalog, const core::MaterialShaderRegistry& shaders,
                                       const MaterialResolver::FindTexture& findTexture, std::string_view path,
                                       const GraphShader& graphShader, std::set<std::string>& visited,
                                       std::string& error)
{
    const AssetCatalogEntry* const entry = MaterialTextureReferences::FindEntry(catalog, core::AssetType::Material, path, ".rmat");
    if (entry == nullptr)
    {
        error = "the parent \"" + std::string(path) + "\" does not exist";
        return std::nullopt;
    }
    if (visited.size() >= kMaxChain || !visited.insert(entry->m_cookedPath).second)
    {
        error = "the parents of the material form a cycle";
        return std::nullopt;
    }
    LoadedParent parent;
    parent.id = core::AssetId::FromPath(entry->m_cookedPath);
    parent.name = entry->m_name;
    if (!IsSource(entry->m_file))
    {
        // One of a model: only its cooked file says it.
        const auto relative = core::Paths::FromUtf8(entry->m_cookedPath);
        const auto bytes = relative
            ? core::FileSystem::ReadBinary(catalog.GetDesc().m_cookedDirectory / *relative)
            : std::nullopt;
        core::MaterialView view;
        if (!bytes || core::MaterialView::Open(*bytes, view) != core::AssetReadResult::Success)
        {
            error = "the parent \"" + std::string(path) + "\" is not cooked";
            return std::nullopt;
        }
        parent.resolved = assetmeta::MaterialWriter::Read(view);
        parent.values = parent.resolved;
        if (entry->m_file.extension() == assetmeta::MaterialGraphFile::kExtension)
        {
            parent.graphShader = graphShader(*entry);
            if (!parent.graphShader)
            {
                error = "the parent \"" + std::string(path) + "\" has errors in its graph";
                return std::nullopt;
            }
        }
        return parent;
    }
    const auto source = ReadSource(entry->m_file, error);
    if (!source)
    {
        return std::nullopt;
    }
    std::optional<LoadedParent> above;
    std::optional<MaterialResolver::Parent> base;
    if (source->m_isInstance)
    {
        above = LoadParent(catalog, shaders, findTexture, source->m_parent, graphShader, visited, error);
        if (!above)
        {
            return std::nullopt;
        }
        base = MaterialResolver::Parent{above->id, &above->resolved};
    }
    std::vector<std::string> errors;
    if (above)
    {
        parent.graphShader = above->graphShader;
    }
    auto resolved = parent.graphShader
        ? MaterialResolver::Resolve(*source, base, *parent.graphShader, findTexture, errors)
        : MaterialResolver::Resolve(*source, base, shaders, findTexture, errors);
    if (!resolved)
    {
        error = "the parent \"" + std::string(path) + "\" is not valid: " + Join(errors);
        return std::nullopt;
    }
    parent.resolved = std::move(*resolved);
    parent.values = parent.resolved;
    if (above)
    {
        parent.values = std::move(above->values);
        Overlay(parent.values.m_parameters, parent.resolved.m_parameters);
        Overlay(parent.values.m_textures, parent.resolved.m_textures);
        parent.values.m_alphaCutoff = parent.resolved.m_alphaCutoff;
        parent.values.m_parent = parent.resolved.m_parent;
    }
    return parent;
}

// In the order of the shader, so that the lists compare equal whatever the order of the edits.
template <class T, class Desc>
void Sort(std::vector<T>& list, const std::vector<Desc>& order)
{
    std::ranges::stable_sort(list, {}, [&order](const T& item) {
        return std::ranges::find_if(order, [&item](const Desc& desc) { return desc.m_name == item.m_name; })
            - order.begin();
    });
}

void Sort(MaterialSource& source, const core::MaterialShaderDesc& shader)
{
    Sort(source.m_parameters, shader.m_parameters);
    Sort(source.m_textures, shader.m_textures);
    Sort(source.m_options, shader.m_options);
}

// In the order of the lists of a graph.
template <class T, class Entry, class NameOf>
void Sort(std::vector<T>& list, const std::vector<Entry>& order, const NameOf& nameOf)
{
    std::ranges::stable_sort(list, {}, [&](const T& item) {
        return std::ranges::find_if(order, [&](const Entry& entry) { return nameOf(entry) == item.m_name; })
            - order.begin();
    });
}

// What is written: without the overrides of no texture, nor a cutoff that nothing uses.
MaterialSource Effective(MaterialSource source, core::MaterialBlendMode blendMode)
{
    std::erase_if(source.m_textures, [](const assetmeta::MaterialSourceTexture& t) { return t.m_path.empty(); });
    if (blendMode != core::MaterialBlendMode::Masked)
    {
        source.m_alphaCutoff.reset();
    }
    return source;
}

// Forgets the values whose names and types a shader does not have.
void Keep(MaterialSource& source, const core::MaterialShaderDesc& shader)
{
    std::erase_if(source.m_parameters, [&shader](const assetmeta::MaterialSourceParameter& value) {
        return std::ranges::none_of(shader.m_parameters, [&value](const core::MaterialParameterDesc& desc) {
            return desc.m_name == value.m_name && static_cast<std::uint32_t>(desc.m_type) == value.m_count;
        });
    });
    std::erase_if(source.m_textures, [&shader](const assetmeta::MaterialSourceTexture& value) {
        return std::ranges::none_of(shader.m_textures, [&value](const core::MaterialTextureDesc& desc) {
            return desc.m_name == value.m_name;
        });
    });
    std::erase_if(source.m_options, [&shader](const assetmeta::MaterialSourceOption& value) {
        return std::ranges::none_of(shader.m_options, [&value](const core::MaterialOptionDesc& desc) {
            return desc.m_name == value.m_name && value.m_value < desc.m_valueCount;
        });
    });
}

// The whole source, for a change of shader or of parent.
class SourceCommand final : public IEditCommand
{
public:
    SourceCommand(MaterialSource& source, MaterialSource other, std::function<void()> changed)
        : m_source(source)
        , m_other(std::move(other))
        , m_changed(std::move(changed))
    {
    }

    void Undo() override { Swap(); }
    void Redo() override { Swap(); }
    std::size_t GetByteSize() const noexcept override
    {
        return sizeof(*this) + m_other.m_parameters.size() * sizeof(assetmeta::MaterialSourceParameter)
            + m_other.m_textures.size() * sizeof(assetmeta::MaterialSourceTexture);
    }

private:
    void Swap()
    {
        std::swap(m_source, m_other);
        m_changed();
    }

    MaterialSource& m_source;
    MaterialSource m_other;
    std::function<void()> m_changed;
};

} // namespace

MaterialDocument::MaterialDocument(AssetCatalogEntry entry, const AssetCatalog& catalog,
                                   const core::MaterialShaderRegistry& shaders,
                                   const assetmeta::MaterialNodeLibrary* nodes)
    : m_entry(std::move(entry))
    , m_catalog(catalog)
    , m_shaders(shaders)
    , m_file(m_entry.m_file)
    , m_properties(m_types, m_source, m_inheritance,
                   [this](core::AssetId id) { return MaterialTextureReferences::FindPath(m_catalog, m_texturePaths, id); })
    , m_nodes(nodes)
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
    m_types.Freeze();
}

std::unique_ptr<MaterialDocument> MaterialDocument::Open(const AssetCatalogEntry& entry, const AssetCatalog& catalog,
                                                         const core::MaterialShaderRegistry& shaders,
                                                         std::vector<std::string>& errors,
                                                         const assetmeta::MaterialNodeLibrary* nodes)
{
    if (!IsSource(entry.m_file))
    {
        if (entry.m_file.empty() && entry.m_cookedPath.starts_with("Engine/"))
        {
            errors.push_back(entry.m_path + " is content of the engine: objects and previews show it, and it has no "
                             "source in the project to edit.");
            return nullptr;
        }
        errors.push_back(entry.m_path
                         + " is inside of a model: in the settings of the model, set it to import its materials, and "
                           "edit the files that it writes.");
        return nullptr;
    }
    std::unique_ptr<MaterialDocument> document(new MaterialDocument(entry, catalog, shaders, nodes));
    std::string error;
    if (!document->Reload(error))
    {
        errors.push_back(std::move(error));
        return nullptr;
    }
    return document;
}

std::shared_ptr<const core::MaterialShaderDesc> MaterialDocument::FindGraphShader(const AssetCatalogEntry& entry)
{
    std::string error;
    SettingsTextFile file(entry.m_file);
    if (m_nodes == nullptr || !file.Read(error))
    {
        return nullptr;
    }
    std::string key = entry.m_cookedPath + '\n' + file.GetText();
    if (const auto found = m_graphShaders.find(key); found != m_graphShaders.end())
    {
        return found->second;
    }
    std::vector<std::string> errors;
    const auto graph = assetmeta::MaterialGraphFile::Read(file.GetText(), *m_nodes, errors);
    std::vector<assetmeta::MaterialGraphDiagnostic> diagnostics;
    auto compiled = graph ? assetmeta::MaterialGraphCompiler::Compile(*graph, entry.m_cookedPath, *m_nodes, m_shaders,
                                                                      diagnostics)
                          : std::nullopt;
    if (!compiled)
    {
        return nullptr;
    }
    // The compiled one is sorted by name; only the block of the material cares.
    auto shader = std::make_shared<core::MaterialShaderDesc>(std::move(compiled->m_shader));
    Sort(shader->m_parameters, graph->m_parameters,
         [](const assetmeta::MaterialGraphParameter& p) -> const std::string& { return p.m_desc.m_name; });
    Sort(shader->m_textures, graph->m_textures,
         [](const assetmeta::MaterialGraphTexture& t) -> const std::string& { return t.m_source.m_name; });
    m_graphShaders.emplace(std::move(key), shader);
    return shader;
}

void MaterialDocument::RefreshInheritance()
{
    m_inheritance = {};
    m_parentDescription.reset();
    m_parentId = {};
    m_parentError.clear();
    m_isSrgb.clear();
    m_isDescribed = false;
    if (m_source.m_isInstance)
    {
        const MaterialResolver::FindTexture findTexture = [this](std::string_view path,
                                                                 core::MaterialTextureUsage usage) {
            const auto id = MaterialTextureReferences::FindId(m_catalog, path, usage, m_isSrgb);
            if (id)
            {
                m_texturePaths.insert_or_assign(id->m_value, std::string(path));
            }
            return id;
        };
        std::set<std::string> visited{m_entry.m_cookedPath};
        const GraphShader graphShader = [this](const AssetCatalogEntry& entry) { return FindGraphShader(entry); };
        auto parent =
            LoadParent(m_catalog, m_shaders, findTexture, m_source.m_parent, graphShader, visited, m_parentError);
        if (!parent)
        {
            return;
        }
        m_parentId = parent->id;
        m_parentDescription = std::move(parent->resolved);
        m_inheritance.m_parent = std::move(parent->values);
        m_inheritance.m_parentName = std::move(parent->name);
        m_inheritance.m_graphShader = std::move(parent->graphShader);
        m_inheritance.m_shader = m_inheritance.m_graphShader ? m_inheritance.m_graphShader.get()
                                                             : m_shaders.FindShader(m_inheritance.m_parent.m_shader);
    }
    else
    {
        m_inheritance.m_shader = m_shaders.FindShader(m_source.m_shader);
    }
    if (m_inheritance.m_shader != nullptr)
    {
        Sort(m_source, *m_inheritance.m_shader);
        Sort(m_saved, *m_inheritance.m_shader);
    }
}

const std::optional<MaterialDescription>& MaterialDocument::GetDescription()
{
    if (m_isDescribed && m_described == m_source)
    {
        return m_description;
    }
    m_described = m_source;
    m_isDescribed = true;
    m_errors.clear();
    m_description.reset();
    std::optional<MaterialResolver::Parent> parent;
    core::MaterialBlendMode blendMode = m_source.m_blendMode;
    if (m_source.m_isInstance)
    {
        if (!m_parentDescription)
        {
            m_errors.push_back(m_parentError);
            return m_description;
        }
        parent = MaterialResolver::Parent{m_parentId, &*m_parentDescription};
        blendMode = m_parentDescription->m_blendMode;
    }
    const auto findTexture = [this](std::string_view path, core::MaterialTextureUsage usage) {
        const auto id = MaterialTextureReferences::FindId(m_catalog, path, usage, m_isSrgb);
        if (id)
        {
            m_texturePaths.insert_or_assign(id->m_value, std::string(path));
        }
        return id;
    };
    m_description = m_inheritance.m_graphShader
        ? MaterialResolver::Resolve(Effective(m_source, blendMode), parent, *m_inheritance.m_graphShader, findTexture,
                                    m_errors)
        : MaterialResolver::Resolve(Effective(m_source, blendMode), parent, m_shaders, findTexture, m_errors);
    return m_description;
}

bool MaterialDocument::SetShader(std::string shader)
{
    const core::MaterialShaderDesc* const desc = m_shaders.FindShader(shader);
    if (m_source.m_isInstance || desc == nullptr)
    {
        return false;
    }
    m_session.Finish();
    if (shader == m_source.m_shader)
    {
        return true;
    }
    MaterialSource before = m_source;
    m_source.m_shader = std::move(shader);
    Keep(m_source, *desc);
    m_history.Push("Change Shader", std::make_unique<SourceCommand>(m_source, std::move(before),
                                                                    [this] { RefreshInheritance(); }));
    RefreshInheritance();
    return true;
}

bool MaterialDocument::SetParent(core::AssetId parent)
{
    const AssetCatalogEntry* const entry = m_catalog.Find(parent);
    if (!m_source.m_isInstance || entry == nullptr || entry->m_type != core::AssetType::Material)
    {
        return false;
    }
    m_session.Finish();
    if (entry->m_cookedPath == m_source.m_parent)
    {
        return true;
    }
    std::set<std::string> visited{m_entry.m_cookedPath};
    std::string error;
    // Without the textures: only whether it can be read, and its shader.
    const auto findTexture = [this](std::string_view path, core::MaterialTextureUsage usage) {
        return MaterialTextureReferences::FindId(m_catalog, path, usage, m_isSrgb);
    };
    const GraphShader graphShader = [this](const AssetCatalogEntry& found) { return FindGraphShader(found); };
    const auto loaded =
        LoadParent(m_catalog, m_shaders, findTexture, entry->m_cookedPath, graphShader, visited, error);
    if (!loaded)
    {
        return false;
    }
    MaterialSource before = m_source;
    m_source.m_parent = entry->m_cookedPath;
    if (const core::MaterialShaderDesc* const desc =
            loaded->graphShader ? loaded->graphShader.get() : m_shaders.FindShader(loaded->values.m_shader))
    {
        Keep(m_source, *desc);
    }
    m_history.Push("Change Parent", std::make_unique<SourceCommand>(m_source, std::move(before),
                                                                    [this] { RefreshInheritance(); }));
    RefreshInheritance();
    return true;
}

bool MaterialDocument::Save(std::string& error)
{
    if (!GetDescription())
    {
        error = Join(m_errors);
        return false;
    }
    const core::MaterialBlendMode blendMode =
        m_source.m_isInstance ? m_parentDescription->m_blendMode : m_source.m_blendMode;
    if (!m_file.Write(MaterialSourceFile::Write(Effective(m_source, blendMode)), error))
    {
        return false;
    }
    m_saved = m_source;
    m_history.MarkSaved();
    return true;
}

bool MaterialDocument::Reload(std::string& error)
{
    // Checked first: an invalid file must change nothing.
    auto read = ReadSource(m_file.GetPath(), error);
    if (!read || !m_file.Read(error))
    {
        return false;
    }
    if (const core::MaterialShaderDesc* const shader = m_inheritance.m_shader)
    {
        Sort(*read, *shader);
    }
    // The same as what was saved, and nothing to forget: the undo stays.
    if (*read != m_saved || m_source != m_saved)
    {
        m_source = *read;
        m_saved = std::move(*read);
        m_history.Clear();
    }
    RefreshInheritance();
    return true;
}

} // namespace reality::editor
