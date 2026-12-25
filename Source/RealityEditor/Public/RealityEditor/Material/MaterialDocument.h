#pragma once

#include <RealityAssetMeta/Material/MaterialDescription.h>
#include <RealityAssetMeta/Material/MaterialSource.h>
#include <RealityCore/Reflection/TypeRegistry.h>
#include <RealityEditor/Assets/AssetCatalogEntry.h>
#include <RealityEditor/Commands/PropertyEditSession.h>
#include <RealityEditor/Commands/UndoHistory.h>
#include <RealityEditor/Material/MaterialPropertySource.h>
#include <RealityEditor/Project/SettingsTextFile.h>

#include <cstdint>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace reality::core
{
class MaterialShaderRegistry;
struct MaterialShaderDesc;
}

namespace reality::assetmeta
{
class MaterialNodeLibrary;
}

namespace reality::editor
{

class AssetCatalog;

// A .rmaterial or a .rmatinst while it is edited: the source, its undo and its file, without interface. Changing the shader
// or the parent is one step, which keeps the values whose names and types are still there and forgets the others; undoing it
// brings them back.
//
// Ownership: MaterialEditor. The catalog and the shaders must outlive it.
// Threads: the Game Thread. Open, Save and Reload block on the disk.
class MaterialDocument
{
public:
    // nullptr, with the reasons in errors, if the source cannot be read. A material without a file of its own, inside of a
    // model, is refused with what to do: import its materials.
    static std::unique_ptr<MaterialDocument> Open(const AssetCatalogEntry& entry, const AssetCatalog& catalog,
                                                  const core::MaterialShaderRegistry& shaders,
                                                  std::vector<std::string>& errors,
                                                  const assetmeta::MaterialNodeLibrary* nodes = nullptr);

    MaterialDocument(const MaterialDocument&) = delete;
    MaterialDocument& operator=(const MaterialDocument&) = delete;

    const assetmeta::MaterialSource& GetSource() const noexcept { return m_source; }
    const MaterialPropertySource::Inheritance& GetInheritance() const noexcept { return m_inheritance; }
    MaterialPropertySource& GetProperties() noexcept { return m_properties; }
    PropertyEditSession& GetSession() noexcept { return m_session; }
    UndoHistory& GetHistory() noexcept { return m_history; }

    // One step of undo each. false, and nothing changes, if there is no such shader, or the parent is this one, one of its
    // instances, or cannot be read.
    bool SetShader(std::string shader); // Of a master.
    bool SetParent(core::AssetId parent); // Of an instance.

    // What the cooker would write now (MaterialResolver). Empty, with the reasons in GetErrors, if the material is not valid;
    // then the preview keeps the last valid one. Computed again only after a change.
    const std::optional<assetmeta::MaterialDescription>& GetDescription();
    const std::vector<std::string>& GetErrors() const noexcept { return m_errors; }

    bool IsModified() const { return m_source != m_saved; }

    // Atomic. false, with the reason in error, if GetDescription is empty, if the file changed in the disk since it was read,
    // or if it cannot be written.
    bool Save(std::string& error);

    // What the disk has now, and forgets the undo. false, with the reason in error, and nothing changes, if it is not valid.
    bool Reload(std::string& error);

    // Reads the parents again: they, or the cooked textures, may have changed.
    // Keeps the values, and the undo.
    void RefreshInheritance();

private:
    std::shared_ptr<const core::MaterialShaderDesc> FindGraphShader(const AssetCatalogEntry& entry);
    MaterialDocument(AssetCatalogEntry entry, const AssetCatalog& catalog, const core::MaterialShaderRegistry& shaders,
                     const assetmeta::MaterialNodeLibrary* nodes);

    AssetCatalogEntry m_entry;
    const AssetCatalog& m_catalog;
    const core::MaterialShaderRegistry& m_shaders;
    core::TypeRegistry m_types; // Before the properties, which use it.
    SettingsTextFile m_file;
    assetmeta::MaterialSource m_source;
    assetmeta::MaterialSource m_saved; // As it is in the disk.
    MaterialPropertySource::Inheritance m_inheritance;
    std::optional<assetmeta::MaterialDescription> m_description;
    assetmeta::MaterialSource m_described; // The one that m_description is of.
    bool m_isDescribed = false;
    std::vector<std::string> m_errors;
    UndoHistory m_history; // Its commands use m_source and m_properties.
    PropertyEditSession m_session{m_history};
    MaterialPropertySource m_properties;
    // Of an instance: its parent as MaterialResolver takes it, without what is below it, which m_inheritance adds.
    std::optional<assetmeta::MaterialDescription> m_parentDescription;
    core::AssetId m_parentId{};
    std::string m_parentError;
    std::map<std::uint64_t, std::string> m_texturePaths; // The source path of each texture id that was resolved.
    std::map<std::string, bool> m_isSrgb; // Of the cooked textures that were looked at.
    const assetmeta::MaterialNodeLibrary* m_nodes = nullptr; // Null: the parameters of a graph are not known.
    // By the path and the text of each graph. Kept, so that no description takes the address of an older one.
    std::map<std::string, std::shared_ptr<const core::MaterialShaderDesc>> m_graphShaders;
};

} // namespace reality::editor
