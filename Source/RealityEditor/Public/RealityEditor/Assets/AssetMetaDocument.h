#pragma once

#include <RealityAssetMeta/AssetCookSettings.h>
#include <RealityAssetMeta/CookPolicy.h>
#include <RealityEditor/Assets/AssetMetaPropertySource.h>
#include <RealityEditor/Assets/EditedAssetMeta.h>
#include <RealityEditor/Commands/PropertyEditSession.h>
#include <RealityEditor/Commands/UndoHistory.h>

#include <filesystem>
#include <memory>
#include <span>
#include <string>
#include <vector>

namespace reality::editor
{

// The settings of the assets selected in the browser, while they are edited. Like the import settings of Unity, nothing is
// written nor cooked until Apply, because cooking takes time; it has its own undo, apart from the one of the scene.
//
// It neither cooks nor knows the cooker: whoever calls Apply cooks the sources again (Ticket E.17).
//
// Ownership: the inspector of assets. types must outlive it. Threads: the Game Thread.
class AssetMetaDocument
{
public:
    // sourcePaths: of the same importer. A source without .rmeta gets the default one, which only Apply writes. nullptr, with
    // the reasons in errors, if some file cannot be read: it is never replaced by a default one.
    static std::unique_ptr<AssetMetaDocument> Open(const core::TypeRegistry& types, std::filesystem::path sourceRoot,
                                                   std::span<const std::string> sourcePaths, assetmeta::CookPolicy policy,
                                                   std::vector<std::string>& errors);

    AssetMetaDocument(const AssetMetaDocument&) = delete;
    AssetMetaDocument& operator=(const AssetMetaDocument&) = delete;

    std::span<const EditedAssetMeta> GetAssets() const noexcept { return m_assets; }
    const assetmeta::CookPolicy& GetPolicy() const noexcept { return m_policy; }
    AssetMetaPropertySource& GetSource() noexcept { return m_source; }
    PropertyEditSession& GetSession() noexcept { return m_session; }
    UndoHistory& GetHistory() noexcept { return m_history; }

    bool IsModified() const; // Some asset is not as in the disk.

    // Writes the changed .rmeta, each one atomically, and returns their sources. One that fails is added to errors and
    // stays modified. A file that changed in the disk since it was read is a failure too, instead of being replaced.
    std::vector<std::string> Apply(std::vector<std::string>& errors);

    void Revert(); // As in the last Open or Apply, and forgets the undo.

private:
    AssetMetaDocument(const core::TypeRegistry& types, std::filesystem::path sourceRoot, assetmeta::CookPolicy policy,
                      assetmeta::AssetCookSettings defaults, std::vector<EditedAssetMeta> assets);

    const core::TypeRegistry& m_types;
    std::filesystem::path m_sourceRoot;
    assetmeta::CookPolicy m_policy;
    assetmeta::AssetCookSettings m_defaults;
    std::vector<EditedAssetMeta> m_assets;
    UndoHistory m_history;
    PropertyEditSession m_session{m_history};
    AssetMetaPropertySource m_source;
};

} // namespace reality::editor
