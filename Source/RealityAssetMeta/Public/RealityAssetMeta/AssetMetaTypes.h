#pragma once

#include <RealityAssetMeta/AssetCookSettings.h>
#include <RealityAssetMeta/AssetImportSettings.h>
#include <RealityAssetMeta/AssetImporterKind.h>

namespace reality::core
{
class TypeRegistry;
struct TypeInfo;
}

namespace reality::assetmeta
{

// Reflection of the settings: the files, the inspector and the resolver know them only through it.
//
// The names of the properties are the keys of the files, in PascalCase and without prefix: "MaxDimension",
// "Clusters.GroupSize". Do not rename them without a new AssetImporterKinds::GetSettingsVersion. Each one has its
// core::PropertyMetadata (name, help, limits, unit), which core::MetadataValidator checks in a test.
class AssetMetaTypes
{
public:
    AssetMetaTypes() = delete;

    // Every type of AssetImportSettings and AssetCookSettings, and those inside. Once for each registry, before Freeze.
    static void Register(core::TypeRegistry& registry);

    // The alternative of the kind, with its default values.
    static AssetImportSettings MakeImportSettings(AssetImporterKind kind);
    static AssetCookSettings MakeCookSettings(AssetImporterKind kind);

    // The type of the alternative, and the address of its object. nullptr for monostate.
    static const core::TypeInfo* GetType(const core::TypeRegistry& registry, const AssetImportSettings& settings) noexcept;
    static const core::TypeInfo* GetType(const core::TypeRegistry& registry, const AssetCookSettings& settings) noexcept;
    static void* GetData(AssetImportSettings& settings) noexcept; // Not GetObject, a macro of Windows.
    static void* GetData(AssetCookSettings& settings) noexcept;
};

} // namespace reality::assetmeta
