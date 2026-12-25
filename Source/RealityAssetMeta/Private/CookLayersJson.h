#pragma once

#include <JsonText.h>

#include <RealityAssetMeta/AssetImporterKind.h>
#include <RealityAssetMeta/CookLayers.h>

#include <string>
#include <vector>

namespace reality::core
{
class TypeRegistry;
}

namespace reality::assetmeta
{

// The keys "cook", "platforms" and "profiles", which a .rmeta and each importer of Assets.rcook have.
class CookLayersJson
{
public:
    CookLayersJson() = delete;

    // object: the one that may have the three keys. where: prefix of the messages.
    static bool Read(const core::TypeRegistry& types, AssetImporterKind kind, const rapidjson::Value& object,
                     const std::string& where, CookLayers& layers, std::vector<std::string>& errors);

    // Writes the keys that have something, inside the object that the writer is in.
    static void Write(JsonText::Writer& writer, const core::TypeRegistry& types, const CookLayers& layers);
};

} // namespace reality::assetmeta
