#include <Cook/StandaloneMaterialCooker.h>

#include <Output/LogicalPath.h>

#include <RealityAssetMeta/Material/MaterialResolver.h>
#include <RealityAssetMeta/Material/MaterialSource.h>
#include <RealityAssetMeta/Material/MaterialSourceFile.h>

#include <RealityCore/Formats/CorePbrMaterial.h>
#include <RealityCore/Platform/FileSystem.h>
#include <RealityCore/Platform/Paths.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <map>
#include <optional>
#include <string_view>
#include <system_error>
#include <utility>

namespace reality::cooker
{

namespace
{

// A material of the run, by the path of its .rmat.
struct Entry
{
    std::string sourcePath{}; // Empty for one of a model.
    std::optional<assetmeta::MaterialSource> source{}; // Empty for one of a model, and if the file could not be read.
    std::optional<std::size_t> imported{}; // Position in materials, for one of a model.

    // Filled once resolved: what its .rmat will say, with the textures named by their tokens.
    bool isResolved = false;
    std::optional<assetmeta::MaterialDescription> description{};
};

using Entries = std::map<std::string, Entry>;

// The path of a texture is only known once every material has asked for its own, so the descriptions name each one by a
// token until then: its position here plus one.
struct TextureToken
{
    std::size_t source = 0; // Of TextureLibrary.
    TextureVariant variant = TextureVariant::Color;
};

core::AssetId AddToken(std::vector<TextureToken>& tokens, std::size_t source, TextureVariant variant)
{
    tokens.push_back({source, variant});
    return core::AssetId{tokens.size()};
}

std::optional<assetmeta::MaterialSource> ReadSource(const std::filesystem::path& sourceRoot, const std::string& relativePath,
                                         const CookSettings& settings, CookReport& report)
{
    const auto relative = core::Paths::FromUtf8(relativePath);
    const std::filesystem::path file = relative ? sourceRoot / *relative : std::filesystem::path();
    std::error_code error;
    const std::uintmax_t size = std::filesystem::file_size(file, error);
    if (error || size > settings.maxSourceBytes)
    {
        report.AddError(error ? "cannot read the file" : "the file is larger than sys.Cooker.MaxSourceFileMB");
        return std::nullopt;
    }
    const auto text = core::FileSystem::ReadBinary(file);
    if (!text)
    {
        report.AddError("cannot read the file");
        return std::nullopt;
    }
    const bool isInstance = LogicalPath::ToLower(relativePath).ends_with(".rmatinst");
    std::vector<std::string> errors;
    auto source = assetmeta::MaterialSourceFile::Read(
        std::string_view(reinterpret_cast<const char*>(text->data()), text->size()), isInstance, errors);
    for (const std::string& message : errors)
    {
        report.AddError(message);
    }
    return source;
}

// The token of the texture of a path, for the use that a shader gives it.
std::optional<core::AssetId> FindTexture(std::string_view path, core::MaterialTextureUsage usage, TextureLibrary& library,
                                         std::vector<TextureToken>& tokens, CookReport& report)
{
    const std::optional<std::size_t> image = library.FindByAssetPath(std::string(path), report);
    if (!image)
    {
        return std::nullopt;
    }
    switch (usage)
    {
    case core::MaterialTextureUsage::Color:
        return AddToken(tokens, *image, TextureVariant::Color);
    case core::MaterialTextureUsage::Data:
        return AddToken(tokens, *image, TextureVariant::Data);
    case core::MaterialTextureUsage::Normal:
        break;
    }
    const std::optional<bool> gray = library.IsGray(*image, report);
    if (!gray || *gray)
    {
        if (gray)
        {
            report.AddError("a texture needs a normal map, and \"" + std::string(path) +
                            "\" is a gray image, such as a height map");
        }
        return std::nullopt;
    }
    return AddToken(tokens, *image, TextureVariant::Normal);
}

// Asks the library for the textures that the source of a resolved material gives.
void RequireTextures(const Entry& entry, const std::vector<TextureToken>& tokens, TextureLibrary& library)
{
    for (const assetmeta::MaterialSourceTexture& texture : entry.source->m_textures)
    {
        const auto& bound = entry.description->m_textures;
        const auto found = std::find_if(bound.begin(), bound.end(), [&texture](const auto& candidate) {
            return candidate.m_name == texture.m_name;
        });
        const TextureToken& token = tokens[found->m_texture.m_value - 1];
        // Which channels a shader reads is not known, except for the occlusion of Core_PBR, which is only the red one:
        // as in a model, so that an imported material cooks the same textures.
        const bool singleChannel = entry.description->m_shader == core::CorePbrMaterial::kShader &&
                                   texture.m_name == core::CorePbrMaterial::kOcclusionTexture;
        library.Require(token.source, token.variant, singleChannel);
    }
}

// The master of an instance, following its parents. Empty if there is none, with the reason in the report unless the
// fault is in another file, which has reported it.
std::optional<std::string> FindMaster(const Entries& entries, const std::string& path, CookReport& report)
{
    std::vector<std::string> chain{path};
    while (true)
    {
        const Entry& entry = entries.at(chain.back());
        if (!entry.source || !entry.source->m_isInstance)
        {
            return chain.back();
        }
        const std::string& parent = entry.source->m_parent;
        const bool isOwn = chain.size() == 1;
        if (const auto repeated = std::find(chain.begin(), chain.end(), parent); repeated != chain.end())
        {
            std::string cycle;
            for (auto step = repeated; step != chain.end(); ++step)
            {
                cycle += *step + " -> ";
            }
            report.AddError("the parents of the material form a cycle: " + cycle + parent);
            return std::nullopt;
        }
        if (!entries.contains(parent))
        {
            if (isOwn)
            {
                const std::string lower = LogicalPath::ToLower(parent);
                const auto other = std::find_if(entries.begin(), entries.end(), [&lower](const auto& candidate) {
                    return LogicalPath::ToLower(candidate.first) == lower;
                });
                report.AddError("the parent \"" + parent + "\" does not exist" +
                                (other != entries.end() ? ": it differs only in case from \"" + other->first + "\""
                                 : lower.ends_with(".rmat")
                                     ? std::string()
                                     : std::string(": a parent is named by the path of its .rmat")));
            }
            else
            {
                report.AddError("its parent \"" + chain[1] + "\" has a parent that does not exist");
            }
            return std::nullopt;
        }
        chain.push_back(parent);
    }
}

} // namespace

void StandaloneMaterialCooker::Cook(const std::filesystem::path& sourceRoot,
                                    const std::vector<std::string>& relativePaths, const CookSettings& settings,
                                    const core::MaterialShaderRegistry& shaders, TextureLibrary& textures,
                                    std::vector<PendingMaterial>& materials, const SourceCatalog& catalog,
                                    CookReport& report)
{
    if (relativePaths.empty())
    {
        return;
    }
    Entries entries;
    std::vector<TextureToken> tokens;
    for (std::size_t i = 0; i < materials.size(); ++i)
    {
        Entry entry;
        entry.imported = i;
        entry.isResolved = true;
        entry.description = materials[i].material;
        for (const BoundTexture& texture : materials[i].textures)
        {
            entry.description->m_textures.push_back(
                {texture.name, AddToken(tokens, texture.source, texture.variant), texture.addressU, texture.addressV,
                 texture.filter, texture.texCoordSet});
        }
        entries.emplace(materials[i].path, std::move(entry));
    }
    std::vector<std::string> paths; // Of the .rmat of the sources, in their order.
    for (const std::string& sourcePath : relativePaths)
    {
        report.SetContext(sourcePath);
        std::string path = catalog.GetIdentity(sourcePath) + ".rmat";
        Entry entry;
        entry.sourcePath = sourcePath;
        entry.source = ReadSource(sourceRoot, sourcePath, settings, report);
        if (!entries.emplace(path, std::move(entry)).second)
        {
            report.AddError("two materials would be written to \"" + path + "\"");
            continue;
        }
        paths.push_back(std::move(path));
    }

    // A parent is named by its identity path or by the current place of its source.
    const auto exists = [&entries](std::string_view path) { return entries.contains(std::string(path)); };
    for (const std::string& path : paths)
    {
        Entry& entry = entries.at(path);
        if (entry.source && entry.source->m_isInstance)
        {
            report.SetContext(entry.sourcePath);
            entry.source->m_parent = catalog.ResolveAssetPath(entry.source->m_parent, exists, report);
        }
    }

    const auto resolve = [&](Entry& entry, const std::optional<assetmeta::MaterialResolver::Parent>& parent) {
        report.SetContext(entry.sourcePath);
        entry.isResolved = true;
        std::vector<std::string> errors;
        const auto findTexture = [&](std::string_view path, core::MaterialTextureUsage usage) {
            return FindTexture(path, usage, textures, tokens, report);
        };
        entry.description = assetmeta::MaterialResolver::Resolve(*entry.source, parent, shaders, findTexture, errors);
        for (const std::string& message : errors)
        {
            report.AddError(message);
        }
        if (entry.description)
        {
            RequireTextures(entry, tokens, textures);
        }
    };
    // Masters first: the instances are resolved over them.
    for (const std::string& path : paths)
    {
        Entry& entry = entries.at(path);
        if (entry.source && !entry.source->m_isInstance)
        {
            resolve(entry, std::nullopt);
        }
    }

    std::map<std::string, std::string> masters; // Of each instance.
    for (const std::string& path : paths)
    {
        Entry& entry = entries.at(path);
        if (!entry.source || !entry.source->m_isInstance)
        {
            continue;
        }
        report.SetContext(entry.sourcePath);
        const std::optional<std::string> masterPath = FindMaster(entries, path, report);
        if (!masterPath)
        {
            continue;
        }
        const Entry& master = entries.at(*masterPath);
        if (!master.imported && !master.source)
        {
            continue; // Its file could not be read.
        }
        masters.emplace(path, *masterPath);

        // The chain up to the first that is already resolved, which is resolved from that end.
        std::vector<std::string> chain;
        std::string step = path;
        for (; !entries.at(step).isResolved; step = entries.at(step).source->m_parent)
        {
            chain.push_back(step);
        }
        for (auto next = chain.rbegin(); next != chain.rend(); step = *next++)
        {
            // A parent with errors is stood in for by what the master says, so that the errors of its instances are
            // reported too.
            assetmeta::MaterialDescription standIn;
            standIn.m_shader = master.imported ? master.description->m_shader : master.source->m_shader;
            standIn.m_blendMode = master.imported ? master.description->m_blendMode : master.source->m_blendMode;
            const Entry& above = entries.at(step);
            resolve(entries.at(*next),
                    assetmeta::MaterialResolver::Parent{core::AssetId::FromPath(step),
                                                        above.description ? &*above.description : &standIn});
        }
    }
    report.SetContext({});
    if (report.HasErrors())
    {
        return;
    }

    // Everything is right from here on.
    const auto toPending = [&entries, &tokens](const std::string& path) {
        const Entry& entry = entries.at(path);
        PendingMaterial pending;
        pending.path = path;
        pending.source = entry.sourcePath;
        pending.material = *entry.description;
        pending.material.m_textures.clear();
        for (const assetmeta::MaterialDescription::Texture& texture : entry.description->m_textures)
        {
            const TextureToken& token = tokens[texture.m_texture.m_value - 1];
            pending.textures.push_back({texture.m_name, token.source, token.variant, texture.m_addressU,
                                        texture.m_addressV, texture.m_filter, texture.m_texCoordSet});
        }
        return pending;
    };
    // Masters first, and then the instances.
    std::vector<PendingMaterial> pending;
    for (const std::string& path : paths) // In the order of their sources.
    {
        if (!entries.at(path).source->m_isInstance)
        {
            pending.push_back(toPending(path));
        }
    }
    std::sort(pending.begin(), pending.end(),
              [](const PendingMaterial& a, const PendingMaterial& b) { return a.path < b.path; });
    for (const auto& [path, masterPath] : masters)
    {
        pending.push_back(toPending(path));
    }
    std::move(pending.begin(), pending.end(), std::back_inserter(materials));
}

} // namespace reality::cooker
