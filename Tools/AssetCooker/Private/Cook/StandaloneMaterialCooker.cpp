#include <Cook/StandaloneMaterialCooker.h>

#include <Material/MaterialSourceReader.h>
#include <Material/MaterialValidator.h>
#include <Output/LogicalPath.h>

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
    std::string sourcePath; // Empty for one of a model.
    std::optional<SourceMaterial> source; // Empty for one of a model, and if the file could not be read.
    std::optional<std::size_t> imported; // Position in materials, for one of a model.

    // Filled once checked. For an instance, only its own values.
    bool isValid = false;
    std::vector<MaterialParameterValue> parameters;
    std::vector<BoundTexture> textures;
};

using Entries = std::map<std::string, Entry>;

std::optional<SourceMaterial> ReadSource(const std::filesystem::path& sourceRoot, const std::string& relativePath,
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
    return MaterialSourceReader::Read(*text, isInstance, report);
}

// The textures of a source, with the use that the shader gives them.
bool BindTextures(const SourceMaterial& source, const core::MaterialShaderDesc& shader, TextureLibrary& library,
                  std::vector<BoundTexture>& bound, CookReport& report)
{
    bool isValid = true;
    for (const SourceTexture& texture : source.textures)
    {
        const std::optional<std::size_t> image = library.FindByAssetPath(texture.path, report);
        if (!image)
        {
            isValid = false;
            continue;
        }
        const auto isNamed = [&texture](const core::MaterialTextureDesc& d) { return d.m_name == texture.name; };
        const auto desc = std::find_if(shader.m_textures.begin(), shader.m_textures.end(), isNamed);
        BoundTexture result;
        result.name = texture.name;
        result.source = *image;
        result.addressU = texture.addressU;
        result.addressV = texture.addressV;
        result.filter = texture.filter;
        result.texCoordSet = texture.texCoordSet;
        switch (desc->m_usage)
        {
        case core::MaterialTextureUsage::Color:
            result.variant = TextureVariant::Color;
            break;
        case core::MaterialTextureUsage::Data:
            result.variant = TextureVariant::Data;
            break;
        case core::MaterialTextureUsage::Normal:
        {
            const std::optional<bool> gray = library.IsGray(*image, report);
            if (!gray || *gray)
            {
                if (gray)
                {
                    report.AddError("\"" + texture.name + "\" needs a normal map, and \"" + texture.path +
                                    "\" is a gray image, such as a height map");
                }
                isValid = false;
                continue;
            }
            result.variant = TextureVariant::Normal;
            break;
        }
        }
        // Which channels a shader reads is not known, except for the occlusion of Core_PBR, which is only the red one:
        // as in a model, so that an imported material cooks the same textures.
        const bool singleChannel = shader.m_name == core::CorePbrMaterial::kShader &&
                                   texture.name == core::CorePbrMaterial::kOcclusionTexture;
        library.Require(result.source, result.variant, singleChannel);
        bound.push_back(std::move(result));
    }
    return isValid;
}

// The master of an instance, following its parents. Empty if there is none, with the reason in the report unless the
// fault is in another file, which has reported it.
std::optional<std::string> FindMaster(const Entries& entries, const std::string& path, CookReport& report)
{
    std::vector<std::string> chain{path};
    while (true)
    {
        const Entry& entry = entries.at(chain.back());
        if (!entry.source || !entry.source->isInstance)
        {
            return chain.back();
        }
        const std::string& parent = entry.source->parent;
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
    for (std::size_t i = 0; i < materials.size(); ++i)
    {
        Entry entry;
        entry.imported = i;
        entry.isValid = true;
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
        if (entry.source && entry.source->isInstance)
        {
            report.SetContext(entry.sourcePath);
            entry.source->parent = catalog.ResolveAssetPath(entry.source->parent, exists, report);
        }
    }

    // Masters first: the instances are checked against their shaders.
    const auto check = [&](Entry& entry, const std::string& shaderName) {
        const core::MaterialShaderDesc* const shader = shaders.FindShader(shaderName);
        if (shader == nullptr)
        {
            report.AddError("there is no material shader \"" + shaderName + "\"");
            return;
        }
        auto parameters = MaterialValidator::Check(*entry.source, *shader, report);
        if (parameters && BindTextures(*entry.source, *shader, textures, entry.textures, report))
        {
            entry.parameters = std::move(*parameters);
            entry.isValid = true;
        }
    };
    for (const std::string& path : paths)
    {
        Entry& entry = entries.at(path);
        if (!entry.source || entry.source->isInstance)
        {
            continue;
        }
        report.SetContext(entry.sourcePath);
        check(entry, entry.source->shader);
        const core::MaterialShaderDesc* const shader = shaders.FindShader(entry.source->shader);
        if (!entry.isValid || shader == nullptr)
        {
            continue;
        }
        const core::MaterialBlendMode blendMode = entry.source->blendMode;
        if (blendMode == core::MaterialBlendMode::Blend && !shaders.FindShaderBase(shader->m_shaderBase)->m_canBlend)
        {
            report.AddError("the shader " + shader->m_name + " cannot blend");
            entry.isValid = false;
        }
        if (entry.source->alphaCutoff && blendMode != core::MaterialBlendMode::Masked)
        {
            report.AddError("\"alphaCutoff\" is only for the blend mode \"masked\"");
            entry.isValid = false;
        }
    }

    std::map<std::string, std::string> masters; // Of each instance.
    for (const std::string& path : paths)
    {
        Entry& entry = entries.at(path);
        if (!entry.source || !entry.source->isInstance)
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
        const std::string& shader =
            master.imported ? materials[*master.imported].material.shader : master.source->shader;
        const core::MaterialBlendMode blendMode =
            master.imported ? materials[*master.imported].material.blendMode : master.source->blendMode;
        check(entry, shader);
        if (entry.source->alphaCutoff && blendMode != core::MaterialBlendMode::Masked)
        {
            report.AddError("\"alphaCutoff\" is only for a master of blend mode \"masked\"");
            entry.isValid = false;
        }
        masters.emplace(path, *masterPath);
    }
    report.SetContext({});
    if (report.HasErrors())
    {
        return;
    }

    // Everything is right from here on. Masters first: they are appended before the instances copy them.
    std::map<std::string, PendingMaterial> pendingMasters;
    for (const std::string& path : paths)
    {
        const Entry& entry = entries.at(path);
        if (entry.source->isInstance)
        {
            continue;
        }
        PendingMaterial pending;
        pending.path = path;
        pending.source = entry.sourcePath;
        pending.material.shader = entry.source->shader;
        pending.material.blendMode = entry.source->blendMode;
        pending.material.twoSided = entry.source->twoSided;
        pending.material.alphaCutoff = entry.source->alphaCutoff.value_or(pending.material.alphaCutoff);
        pending.material.options = entry.source->options;
        pending.material.parameters = entry.parameters;
        pending.textures = entry.textures;
        pendingMasters.emplace(path, std::move(pending));
    }

    std::vector<PendingMaterial> instances;
    for (const auto& [path, masterPath] : masters)
    {
        const Entry& master = entries.at(masterPath);
        const MaterialDescription& masterData = master.imported ? materials[*master.imported].material
                                                                : pendingMasters.at(masterPath).material;
        PendingMaterial pending;
        pending.path = path;
        pending.source = entries.at(path).sourcePath;
        pending.material.shader = masterData.shader;
        pending.material.blendMode = masterData.blendMode;
        pending.material.twoSided = masterData.twoSided;
        pending.material.alphaCutoff = masterData.alphaCutoff;
        pending.material.parent = core::AssetId::FromPath(masterPath);

        // From the instance up to the master: the first that gives a value wins.
        std::map<std::string, MaterialParameterValue> parameters;
        std::map<std::string, BoundTexture> bound;
        std::optional<float> alphaCutoff;
        for (std::string step = path; step != masterPath; step = entries.at(step).source->parent)
        {
            const Entry& entry = entries.at(step);
            for (const MaterialParameterValue& value : entry.parameters)
            {
                parameters.emplace(value.name, value);
            }
            for (const BoundTexture& texture : entry.textures)
            {
                bound.emplace(texture.name, texture);
            }
            if (!alphaCutoff)
            {
                alphaCutoff = entry.source->alphaCutoff;
            }
        }
        pending.material.alphaCutoff = alphaCutoff.value_or(pending.material.alphaCutoff);
        for (auto& [name, value] : parameters)
        {
            pending.material.parameters.push_back(std::move(value));
        }
        for (auto& [name, texture] : bound)
        {
            pending.textures.push_back(std::move(texture));
        }
        instances.push_back(std::move(pending));
    }

    for (auto& [path, pending] : pendingMasters)
    {
        materials.push_back(std::move(pending));
    }
    std::move(instances.begin(), instances.end(), std::back_inserter(materials));
}

} // namespace reality::cooker
