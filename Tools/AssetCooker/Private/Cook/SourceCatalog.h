#pragma once

#include <Cook/CookReport.h>
#include <Cook/CookSettings.h>
#include <Cook/ScanResult.h>

#include <RealityAssetMeta/AssetIdentityIndex.h>
#include <RealityAssetMeta/AssetMeta.h>
#include <RealityAssetMeta/CookPolicy.h>
#include <RealityAssetMeta/CookTarget.h>

#include <RealityCore/Reflection/TypeRegistry.h>

#include <cstddef>
#include <filesystem>
#include <functional>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace reality::cooker
{

// The sources of a directory with their .rmeta, the Assets.rcook of the project and the target of the run: who each
// asset is, how it is cooked and what a path in a text means. It never writes.
//
// Lifetime: of a run. Threads: one while it is loaded; then const, from any.
class SourceCatalog
{
public:
    SourceCatalog();

    // settings: of the run, the layer of the defaults. It must outlive the catalog. policyFile: CookRequest::policyFile.
    // Invalid metadata and repeated identities are errors in the report.
    void Load(const std::filesystem::path& root, const ScanResult& sources, const CookSettings& settings,
              CookReport& report, const std::filesystem::path& policyFile = {});

    // platform and profile: as the command line gives them, at most one. false, with an error, for an unknown profile.
    bool SelectTarget(std::optional<assetmeta::CookPlatform> platform, const std::string& profile, CookReport& report);

    // nullptr if the path is not of a source. A source without .rmeta has the default one.
    const assetmeta::AssetMeta* Find(std::string_view sourcePath) const;
    bool HasMetadataFile(std::string_view sourcePath) const;

    // Of the source, or its path without extension.
    std::string GetIdentity(std::string_view sourcePath) const;

    // Every source, by its path.
    std::vector<std::string> GetSourcePaths() const;

    // The settings of the run with those of the asset.
    CookSettings Resolve(std::string_view sourcePath) const;

    // Those of an asset without .rmeta, such as an image inside a model.
    CookSettings ResolveProject(assetmeta::AssetImporterKind kind) const;

    // The bytes of the cooking settings of an importer, for the key of the cache.
    std::vector<std::byte> SerializeSettings(assetmeta::AssetImporterKind kind, const CookSettings& resolved) const;

    // The asset path that a text means: as an identity path if exists says so, otherwise as the current path of its
    // source, otherwise as it is. A warning if both are assets and different.
    std::string ResolveAssetPath(std::string_view assetPath, const std::function<bool(std::string_view)>& exists,
                                 CookReport& report) const;

    const assetmeta::AssetIdentityIndex& GetIndex() const noexcept { return m_index; }
    const core::TypeRegistry& GetTypes() const noexcept { return m_types; }

private:
    struct Source
    {
        assetmeta::AssetMeta meta{};
        bool hasFile = false;
    };

    void ReadPolicy(const std::filesystem::path& file, CookReport& report);
    CookSettings Resolve(assetmeta::AssetImporterKind kind, const assetmeta::CookLayers* asset) const;

    core::TypeRegistry m_types;
    const CookSettings* m_settings = nullptr;
    assetmeta::CookPolicy m_policy;
    assetmeta::CookTarget m_target;
    assetmeta::AssetIdentityIndex m_index;
    std::map<std::string, Source, std::less<>> m_sources; // By path.
};

} // namespace reality::cooker
