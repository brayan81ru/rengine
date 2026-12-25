#pragma once

#include <RealityAssetMeta/CookPolicy.h>
#include <RealityCore/Reflection/TypeRegistry.h>
#include <RealityEditor/Assets/AssetCatalogDesc.h>

#include <optional>
#include <string>
#include <vector>

namespace reality::editor
{

// Assets.rcook of the sources; without it, a project without profiles.
//
// Stateless. Threads: any.
class CookPolicyReader
{
public:
    CookPolicyReader() = delete;

    // types: with those of assetmeta::AssetMetaTypes. Empty, with the reasons in errors, if it cannot be read.
    static std::optional<assetmeta::CookPolicy> Read(const AssetCatalogDesc& desc, const core::TypeRegistry& types,
                                                     std::vector<std::string>& errors);
};

} // namespace reality::editor
