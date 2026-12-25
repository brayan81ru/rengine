#include <RealityEditor/Assets/CookPolicyReader.h>

#include <RealityAssetMeta/CookPolicyFile.h>
#include <RealityCore/Platform/FileSystem.h>

#include <filesystem>
#include <system_error>

namespace reality::editor
{

std::optional<assetmeta::CookPolicy> CookPolicyReader::Read(const AssetCatalogDesc& desc,
                                                            const core::TypeRegistry& types,
                                                            std::vector<std::string>& errors)
{
    std::vector<std::filesystem::path> files;
    if (!desc.m_policyFile.empty())
    {
        files.push_back(desc.m_policyFile);
    }
    for (const AssetSourceRoot& root : desc.m_roots)
    {
        if (desc.m_policyFile.empty() && root.m_prefix.empty())
        {
            files.push_back(root.m_directory / std::string(assetmeta::CookPolicyFile::kFileName));
        }
    }
    for (const std::filesystem::path& file : files)
    {
        std::error_code error;
        if (!std::filesystem::exists(file, error))
        {
            continue;
        }
        const auto text = core::FileSystem::ReadText(file);
        auto policy = text ? assetmeta::CookPolicyFile::Read(types, *text, errors) : std::nullopt;
        if (!policy && errors.empty())
        {
            errors.emplace_back("Assets.rcook cannot be read");
        }
        return policy;
    }
    return assetmeta::CookPolicy{};
}

} // namespace reality::editor
