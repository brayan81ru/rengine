#include <RealityEditor/Mesh/MeshMaterialSlots.h>

#include <RealityEditor/Assets/AssetCatalog.h>
#include <RealityEditor/Assets/AssetMetaDocument.h>
#include <RealityEditor/Properties/PropertyHandle.h>

#include <variant>
#include <vector>

namespace reality::editor
{

const assetmeta::ModelImportSettings* MeshMaterialSlots::GetImport(const AssetMetaDocument& document) noexcept
{
    return document.GetAssets().empty()
        ? nullptr
        : std::get_if<assetmeta::ModelImportSettings>(&document.GetAssets().front().m_meta.m_import);
}

std::optional<std::size_t> MeshMaterialSlots::Find(const assetmeta::ModelImportSettings& settings,
                                                   const MeshFacts& facts, std::size_t slot)
{
    if (slot >= facts.m_slots.size())
    {
        return std::nullopt;
    }
    const std::string& name = facts.m_slots[slot].m_name;
    std::size_t before = 0;
    for (std::size_t i = 0; i < slot; ++i)
    {
        before += facts.m_slots[i].m_name == name ? 1u : 0u;
    }
    for (std::size_t i = 0; i < settings.m_materials.size(); ++i)
    {
        if (settings.m_materials[i].m_name == name && before-- == 0)
        {
            return i;
        }
    }
    return std::nullopt;
}

core::AssetId MeshMaterialSlots::GetMaterial(const assetmeta::ModelImportSettings& settings, const MeshFacts& facts,
                                             std::size_t slot, const AssetCatalog& catalog)
{
    const std::optional<std::size_t> found = Find(settings, facts, slot);
    if (!found || settings.m_materials[*found].m_material.empty())
    {
        return {};
    }
    // By its identity, or by where it is now, as the cooker resolves it.
    const std::string& path = settings.m_materials[*found].m_material;
    const core::AssetId id = core::AssetId::FromPath(path);
    if (catalog.Find(id) == nullptr)
    {
        for (const AssetCatalogEntry& entry : catalog.GetData().m_entries)
        {
            if (entry.m_path == path)
            {
                return entry.m_id;
            }
        }
    }
    return id;
}

bool MeshMaterialSlots::Assign(AssetMetaDocument& document, const MeshFacts& facts, std::size_t slot,
                               const AssetCatalogEntry* material)
{
    const assetmeta::ModelImportSettings* const settings = GetImport(document);
    if (settings == nullptr || settings->m_materialMode != assetmeta::ModelMaterialMode::External
        || slot >= facts.m_slots.size())
    {
        return false;
    }
    const PropertyHandle handle(document.GetSource(), {document.GetAssets().front().m_object}, {"Import", "Materials"});
    PropertyValue value = document.GetSource().Read(document.GetAssets().front().m_object, handle.GetAddress());
    auto* const slots = value.Get<std::vector<assetmeta::ModelMaterialSlot>>();
    if (slots == nullptr)
    {
        return false;
    }
    std::optional<std::size_t> found = Find(*settings, facts, slot);
    if (!found)
    {
        // The model has changed since it was imported.
        const std::string& name = facts.m_slots[slot].m_name;
        std::uint32_t occurrence = 0;
        for (std::size_t i = 0; i < slot; ++i)
        {
            occurrence += facts.m_slots[i].m_name == name ? 1u : 0u;
        }
        found = slots->size();
        slots->push_back({.m_isUnnamed = name.empty(), .m_name = name, .m_occurrence = occurrence});
    }
    (*slots)[*found].m_material = material != nullptr ? material->m_cookedPath : std::string();
    return document.GetSession().SetOnce(handle, value, "Assign Material") == PropertyWriteResult::Success;
}

} // namespace reality::editor
