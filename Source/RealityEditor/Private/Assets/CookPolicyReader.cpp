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
    for (const AssetSourceRoot& root : desc.m_roots)
    {
        const std::filesystem::path file = root.m_directory / std::string(assetmeta::CookPolicyFile::kFileName);
        std::error_code error;
        if (!root.m_prefix.empty() || !std::filesystem::exists(file, error))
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
