#pragma once

#include <RealityAssetMeta/AssetCookSettings.h>
#include <RealityAssetMeta/AssetImporterKind.h>

#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace reality::core
{
class TypeRegistry;
}

namespace reality::assetmeta
{

// Some of the cooking settings of an importer: what one layer says, and nothing about the rest. A setting that is present
// with the default value is not the same as one that is absent: the first one stops the lower layers.
//
// The unit is a leaf of the reflection, such as "MaxDimension" or "Clusters.GroupSize": never a struct, and an array whole.
//
// A value type. types: the registry of AssetMetaTypes, frozen. Threads: one at a time; const functions, from any.
class CookSettingsPatch
{
public:
    explicit CookSettingsPatch(AssetImporterKind kind);

    bool IsEmpty() const noexcept { return m_paths.empty(); }
    bool Has(std::string_view path) const noexcept;
    std::span<const std::string> GetPaths() const noexcept { return m_paths; } // In order of bytes.

    // Copies the setting from source, of the same importer. false, and nothing changes, if there is no such leaf.
    bool Set(const core::TypeRegistry& types, std::string_view path, const AssetCookSettings& source);
    void Clear(std::string_view path); // Nothing if it was not there.

    // Writes the settings that are present in target, of the same importer (asserted).
    void ApplyTo(const core::TypeRegistry& types, AssetCookSettings& target) const;

    // Only those of GetPaths mean something; the others have their defaults.
    const AssetCookSettings& GetValues() const noexcept { return m_values; }

    // The same paths with the same values.
    friend bool operator==(const CookSettingsPatch&, const CookSettingsPatch&) = default;

private:
    AssetCookSettings m_values;
    std::vector<std::string> m_paths;
};

} // namespace reality::assetmeta
