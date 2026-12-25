#pragma once

#include <RealityCore/Formats/AssetId.h>
#include <RealityCore/Formats/AssetType.h>
#include <RealityEditor/Assets/AssetListing.h>
#include <RealityEditorUI/Widgets/EditResult.h>

#include <cstddef>

namespace reality::editor
{

class AssetCatalog;

// The field of an asset in the inspector: its name, a list to choose another one and a target for what is dragged from
// the browser. An asset that the catalog does not have is shown by its id, and stays.
//
// Ownership: the application. The catalog must outlive it. Threads: the Game Thread, during a frame of Dear ImGui.
class AssetPicker
{
public:
    explicit AssetPicker(const AssetCatalog& catalog) noexcept
        : m_catalog(catalog)
    {
    }

    AssetPicker(const AssetPicker&) = delete;
    AssetPicker& operator=(const AssetPicker&) = delete;

    // With the id "##Value". type: the ones that can be chosen; Unknown, any.
    editorui::EditResult Draw(core::AssetId& asset, core::AssetType type, bool isMixed);

    // The text of the field: the name, "None", or "Missing 0x..." with the id.
    static void Describe(const AssetCatalog& catalog, core::AssetId asset, char* text, std::size_t size) noexcept;

private:
    bool DrawList(core::AssetId& asset, core::AssetType type);

    const AssetCatalog& m_catalog;
    AssetListing m_listing;
    AssetQuery m_query;
};

} // namespace reality::editor
