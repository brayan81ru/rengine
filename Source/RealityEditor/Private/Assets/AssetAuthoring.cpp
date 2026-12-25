#include <RealityEditor/Assets/AssetAuthoring.h>

#include <RealityAssetMeta/AssetMetaFile.h>
#include <RealityAssetMeta/AssetMetaTypes.h>
#include <RealityAssetMeta/MaterialGraph/MaterialGraphEdits.h>
#include <RealityAssetMeta/MaterialGraph/MaterialGraphFile.h>
#include <RealityAssetMeta/MaterialGraph/MaterialGraphSource.h>
#include <RealityAssetMeta/MaterialGraph/MaterialNodeLibrary.h>
#include <RealityCore/Assets/AssetPath.h>
#include <RealityCore/Material/CoreMaterialShaders.h>
#include <RealityCore/Material/MaterialShaderRegistry.h>
#include <RealityCore/Platform/FileSystem.h>
#include <RealityCore/Platform/Paths.h>
#include <RealityCore/Reflection/TypeRegistry.h>

#include <optional>
#include <system_error>

namespace reality::editor
{
namespace
{

struct Target
{
    std::filesystem::path file{};
    std::string path{}; // Relative, with the prefix of its root.
};

// Empty, with the reason in error, if the name is not valid or there is no root for the folder.
std::optional<Target> Resolve(const AssetCatalogDesc& desc, std::string_view folder, std::string_view name,
                              std::string_view extension, std::string& error)
{
    Target target;
    target.path = std::string(folder) + (folder.empty() ? "" : "/") + std::string(name) + std::string(extension);
    if (name.empty() || name.find('/') != std::string_view::npos || !core::AssetPath::IsValid(target.path))
    {
        error = "This name cannot be used.";
        return std::nullopt;
    }
    const AssetSourceRoot* root = nullptr;
    for (const AssetSourceRoot& candidate : desc.m_roots)
    {
        if (target.path.starts_with(candidate.m_prefix)
            && (root == nullptr || candidate.m_prefix.size() > root->m_prefix.size()))
        {
            root = &candidate;
        }
    }
    const auto relative = root == nullptr
        ? std::nullopt
        : core::Paths::FromUtf8(std::string_view(target.path).substr(root->m_prefix.size()));
    if (!relative)
    {
        error = "There is no source folder of the project.";
        return std::nullopt;
    }
    target.file = root->m_directory / *relative;
    std::error_code exists;
    if (std::filesystem::exists(target.file, exists))
    {
        error = "It already exists.";
        return std::nullopt;
    }
    return target;
}

std::string WriteAsset(const AssetCatalogDesc& desc, std::string_view folder, std::string_view name,
                       std::string_view extension, std::string_view text)
{
    std::string error;
    const std::optional<Target> target = Resolve(desc, folder, name, extension, error);
    if (!target)
    {
        return error;
    }
    const auto meta = assetmeta::AssetMetaFile::MakeDefault(target->path);
    core::TypeRegistry types;
    assetmeta::AssetMetaTypes::Register(types);
    types.Freeze();
    std::filesystem::path metaFile = target->file;
    metaFile += std::string(assetmeta::AssetMetaFile::kExtension);
    if (!meta || !core::FileSystem::CreateDirectories(target->file.parent_path())
        || !core::FileSystem::WriteText(target->file, text)
        || !core::FileSystem::WriteText(metaFile, assetmeta::AssetMetaFile::Write(types, *meta)))
    {
        return "The file cannot be written.";
    }
    return {};
}

} // namespace

std::string AssetAuthoring::CreateFolder(const AssetCatalogDesc& desc, std::string_view folder, std::string_view name)
{
    std::string error;
    const std::optional<Target> target = Resolve(desc, folder, name, "", error);
    if (!target)
    {
        return error;
    }
    return core::FileSystem::CreateDirectories(target->file) ? std::string() : "The folder cannot be created.";
}

std::string AssetAuthoring::CreateMaterial(const AssetCatalogDesc& desc, std::string_view folder, std::string_view name)
{
    return WriteAsset(desc, folder, name, ".rmaterial",
                      "{\n    \"shader\": \"Core_PBR\",\n    \"parameters\": {\n"
                      "        \"BaseColorFactor\": [0.8, 0.8, 0.8, 1.0],\n        \"MetallicFactor\": 0.0,\n"
                      "        \"RoughnessFactor\": 0.5\n    }\n}\n");
}

std::string AssetAuthoring::CreateMaterialGraph(const AssetCatalogDesc& desc, std::string_view folder,
                                                std::string_view name)
{
    core::MaterialShaderRegistry shaders;
    core::CoreMaterialShaders::Register(shaders);
    shaders.Freeze();
    const assetmeta::MaterialNodeLibrary library(shaders);
    assetmeta::MaterialGraphSource source(library.GetSchema());
    assetmeta::MaterialGraphEdits::MakeDefault(source, "Core_PBR");
    return WriteAsset(desc, folder, name, assetmeta::MaterialGraphFile::kExtension,
                      assetmeta::MaterialGraphFile::Write(source));
}

std::string AssetAuthoring::CreateMaterialInstance(const AssetCatalogDesc& desc, std::string_view folder,
                                                   std::string_view name, std::string_view parent)
{
    // An asset path has no character that a JSON text must escape.
    if (!core::AssetPath::IsValid(parent) || parent.find_first_of("\"\\") != std::string_view::npos)
    {
        return "The parent is not a material.";
    }
    return WriteAsset(desc, folder, name, ".rmatinst",
                      "{\n    \"parent\": \"" + std::string(parent) + "\",\n    \"parameters\": {}\n}\n");
}

} // namespace reality::editor
