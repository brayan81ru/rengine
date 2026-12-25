#pragma once

#include <RealityAssetMeta/AssetImporterKind.h>
#include <RealityAssetMeta/CookLayers.h>
#include <RealityAssetMeta/CookProfile.h>
#include <RealityAssetMeta/CookTarget.h>

#include <map>
#include <optional>
#include <string_view>
#include <vector>

namespace reality::assetmeta
{

// What the project says of the cooking: its profiles, and the settings of the assets that do not give their own. The content
// of Assets.rcook, see docs/formats/rmeta.md.
struct CookPolicy
{
    std::vector<CookProfile> m_profiles{};
    std::map<AssetImporterKind, CookLayers> m_layers{}; // Only of the importers with cooking settings.

    // The target of a profile, with its platform. Empty: there is none with that name (case sensitive).
    std::optional<CookTarget> MakeTarget(std::string_view profile) const;

    friend bool operator==(const CookPolicy&, const CookPolicy&) = default;
};

} // namespace reality::assetmeta
