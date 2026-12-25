#pragma once

#include <RealityCore/Formats/AssetId.h>
#include <RealityCore/Formats/AssetType.h>
#include <RealityEditor/Assets/AssetAssignment.h>
#include <RealityEditor/Assets/AssetListing.h>
#include <RealityEditorUI/Widgets/EditResult.h>

#include <cstddef>
#include <functional>
#include <string>
#include <string_view>

namespace reality::editor
{

class AssetCatalog;
class AssetThumbnails;
struct AssetCatalogEntry;

// The field of an asset, the same in the inspector and in the editors of assets: its name, a list to choose another one, a
// target for what is dragged from the browser and, after SetBrowser, the three tools of the previous editor: assign what is
// selected there, show what is assigned there and take it away. An asset that the catalog does not have is shown by its id,
// and stays.
//
// Read only (inside of ImGui::BeginDisabled): only showing it in the browser stays enabled.
//
// Ownership: the application. The catalog must outlive it. Threads: the Game Thread, during a frame of Dear ImGui.
class AssetPicker
{
public:
    // thumbnails: null for icons. It must outlive the picker.
    explicit AssetPicker(const AssetCatalog& catalog, AssetThumbnails* thumbnails = nullptr) noexcept
        : m_catalog(catalog)
        , m_thumbnails(thumbnails)
    {
    }

    AssetPicker(const AssetPicker&) = delete;
    AssetPicker& operator=(const AssetPicker&) = delete;

    // How the field reaches the browser. Without them there are no tools.
    struct Browser
    {
        std::function<std::string_view()> m_selected{}; // Path of the selected asset or folder; empty: none.
        std::function<void(const std::string& path)> m_reveal{}; // Selects it and shows the panel.
    };

    void SetBrowser(Browser browser) { m_browser = std::move(browser); }

    // With the id "##Value". type: the ones that can be chosen; Unknown, any. canBeNone: false where the field needs an
    // asset. isInherited: asset is what is used without a value of its own, such as the material of a mesh: its name is
    // muted and there is nothing to clear.
    editorui::EditResult Draw(core::AssetId& asset, core::AssetType type, bool isMixed, bool canBeNone = true,
                              bool isInherited = false);

    // selected: null without one. current: of the field.
    static AssetAssignment CheckAssign(const AssetCatalogEntry* selected, core::AssetType type,
                                       core::AssetId current) noexcept;

    // The text of the field: the name, "None", or "Missing 0x..." with the id.
    static void Describe(const AssetCatalog& catalog, core::AssetId asset, char* text, std::size_t size) noexcept;

private:
    bool DrawList(core::AssetId& asset, core::AssetType type, bool canBeNone);
    bool DrawTools(core::AssetId& asset, core::AssetType type, bool isMixed, bool canBeNone, bool isInherited);
    const AssetCatalogEntry* FindSelected(); // What the browser has selected, if it is an asset.

    const AssetCatalog& m_catalog;
    AssetThumbnails* m_thumbnails;
    AssetListing m_listing;
    AssetQuery m_query;
    Browser m_browser{};
    std::string m_selectedPath; // Of the last FindSelected, so that the catalog is not searched in every frame.
    std::size_t m_selectedIndex = 0;
    std::uint64_t m_selectedGeneration = ~std::uint64_t{0};
};

} // namespace reality::editor
