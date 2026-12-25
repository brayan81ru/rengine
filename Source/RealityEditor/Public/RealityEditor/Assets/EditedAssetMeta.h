#pragma once

#include <RealityAssetMeta/AssetMeta.h>
#include <RealityEditor/Properties/PropertyObject.h>

#include <string>

namespace reality::editor
{

// An asset whose settings are being edited. See AssetMetaDocument.
struct EditedAssetMeta
{
    PropertyObject m_object{}; // The position in the document, plus one.
    std::string m_sourcePath; // Relative to the root of the sources. The .rmeta is next to it.
    assetmeta::AssetMeta m_meta;
    assetmeta::AssetMeta m_saved; // As it is in the disk.
};

} // namespace reality::editor
