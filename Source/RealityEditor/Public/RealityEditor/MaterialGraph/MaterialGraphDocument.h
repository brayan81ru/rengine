#pragma once

#include <RealityAssetMeta/Material/MaterialDescription.h>
#include <RealityAssetMeta/MaterialGraph/CompiledMaterialGraph.h>
#include <RealityAssetMeta/MaterialGraph/MaterialGraphDiagnostic.h>
#include <RealityAssetMeta/MaterialGraph/MaterialGraphSource.h>
#include <RealityCore/Reflection/TypeRegistry.h>
#include <RealityEditor/Assets/AssetCatalogEntry.h>
#include <RealityEditor/Commands/PropertyEditSession.h>
#include <RealityEditor/Commands/UndoHistory.h>
#include <RealityEditor/MaterialGraph/MaterialGraphPropertySource.h>
#include <RealityEditor/NodeGraph/INodeGraphDocument.h>
#include <RealityEditor/NodeGraph/NodePropertySource.h>
#include <RealityEditor/Project/SettingsTextFile.h>

#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace reality::assetmeta
{
class MaterialNodeLibrary;
}

namespace reality::core
{
class MaterialShaderRegistry;
}

namespace reality::editor
{

class AssetCatalog;

// A .rmatgraph while it is edited: the source, its undo, its file and what it compiles to, without interface. A step of undo
// keeps the whole source (ValueChangeCommand), except the values of single properties.
//
// Ownership: MaterialGraphEditor. The catalog, the library and the shaders must outlive it.
// Threads: the Game Thread. Open, Save and Reload block on the disk.
class MaterialGraphDocument final : public INodeGraphDocument
{
public:
    // nullptr, with the reasons in errors, if the source cannot be read: it is never replaced by another one.
    static std::unique_ptr<MaterialGraphDocument> Open(const AssetCatalogEntry& entry, const AssetCatalog& catalog,
                                                       const assetmeta::MaterialNodeLibrary& library,
                                                       const core::MaterialShaderRegistry& shaders,
                                                       std::vector<std::string>& errors);

    const assetmeta::MaterialGraphSource& GetSource() const noexcept { return m_source; }
    const assetmeta::MaterialNodeLibrary& GetLibrary() const noexcept { return m_library; }
    MaterialGraphPropertySource& GetProperties() noexcept { return m_properties; }
    NodePropertySource& GetNodeProperties() noexcept { return m_nodeProperties; }
    PropertyEditSession& GetSession() noexcept { return m_session; }
    UndoHistory& GetHistory() noexcept { return m_history; }

    const core::AnnotatedGraph& GetContent() const noexcept override { return m_source.m_content; }
    core::AnnotatedGraph& BeginEdit(std::string label) override;
    void CommitEdit() override;
    void CancelEdit() override;
    bool IsEditing() const noexcept override { return m_before.has_value(); }
    bool IsUnique(const core::NodeType& type) const noexcept override; // The output nodes.
    std::string GetSubtitle(core::NodeId node) const override; // The parameter or the texture that it reads.
    std::any CopyData(std::span<const core::GraphNode> nodes) const override; // Those entries, with their values.
    void PasteData(const std::any& data) override;

    // One step of undo with a change of assetmeta::MaterialGraphEdits. If edit returns false nothing changes.
    bool Edit(std::string label, const std::function<bool(assetmeta::MaterialGraphSource& source)>& edit);

    // Computed again only if the state of the undo is another one, and in each frame of an edit in progress. Without DXC, so
    // it is of this frame. Empty if there is an error in GetDiagnostics.
    const std::optional<assetmeta::CompiledMaterialGraph>& GetCompiled();
    // What the .rmat says besides the shader. Empty if GetCompiled is, or a texture cannot be resolved.
    const std::optional<assetmeta::MaterialDescription>& GetDescription();
    // Of the graph and of its textures, not of DXC. Errors first.
    const std::vector<assetmeta::MaterialGraphDiagnostic>& GetDiagnostics();

    std::string GetText() const; // What Save would write.
    std::string GetMaterialPath() const; // The asset path of its .rmat.

    bool IsModified() const noexcept { return m_history.IsModified(); }

    // Atomic. A graph with errors is saved too, because it is work of the user; the cooker then keeps the last material. false,
    // with the reason in error, if the file changed in the disk since it was read, or if it cannot be written.
    bool Save(std::string& error);
    bool Reload(std::string& error); // As MaterialDocument::Reload.
    void OnAssetsChanged() noexcept { m_isStale = true; } // The textures are resolved again.
    bool HasChangedOnDisk() const { return m_file.HasChangedOnDisk(); }
    const std::map<std::uint64_t, std::string>& GetTexturePaths() const noexcept { return m_texturePaths; }
    // As the findTexture of assetmeta::MaterialResolver.
    std::optional<core::AssetId> FindTexture(std::string_view path, core::MaterialTextureUsage usage);

private:
    MaterialGraphDocument(AssetCatalogEntry entry, const AssetCatalog& catalog,
                          const assetmeta::MaterialNodeLibrary& library, const core::MaterialShaderRegistry& shaders);

    void Compile(); // If it is stale.
    void NameNodes(const assetmeta::MaterialGraphSource& before); // A new node that reads a parameter or a texture gets one.

    AssetCatalogEntry m_entry;
    const AssetCatalog& m_catalog;
    const assetmeta::MaterialNodeLibrary& m_library;
    const core::MaterialShaderRegistry& m_shaders;
    core::TypeRegistry m_types; // Before the properties, which use it.
    std::map<std::uint64_t, std::string> m_texturePaths; // The source path of each texture id that was resolved.
    std::map<std::string, bool> m_isSrgb; // Of the cooked textures that were looked at.
    SettingsTextFile m_file;
    assetmeta::MaterialGraphSource m_source;
    std::optional<assetmeta::MaterialGraphSource> m_before; // Of the open step.
    std::string m_label; // Same.
    std::optional<assetmeta::CompiledMaterialGraph> m_compiled;
    std::optional<assetmeta::MaterialDescription> m_description;
    std::vector<assetmeta::MaterialGraphDiagnostic> m_diagnostics;
    std::uint64_t m_compiledState = 0; // UndoHistory::GetStateId.
    bool m_isStale = true;
    UndoHistory m_history; // Its commands use m_source and the properties.
    PropertyEditSession m_session{m_history};
    MaterialGraphPropertySource m_properties;
    NodePropertySource m_nodeProperties;
};

} // namespace reality::editor
