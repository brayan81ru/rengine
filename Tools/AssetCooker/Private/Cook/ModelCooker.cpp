#include <Cook/ModelCooker.h>

#include <Cache/CookVersions.h>
#include <Cook/MaterialTextureResolver.h>
#include <Import/SceneImporter.h>
#include <Material/ImportedMaterialDescriber.h>
#include <Mesh/LodGenerator.h>
#include <Mesh/MeshBuilder.h>
#include <Mesh/MeshWriter.h>
#include <Mesh/TangentGenerator.h>
#include <Meshlet/ClusterBuilder.h>
#include <Output/LogicalPath.h>

#include <RealityCore/Formats/AssetId.h>
#include <RealityCore/Formats/MeshFormat.h>

#include <algorithm>
#include <string>
#include <utility>

namespace reality::cooker
{

namespace
{

std::size_t TriangleCount(const LodData& lod) noexcept
{
    std::size_t count = 0;
    for (const SubmeshData& submesh : lod.submeshes)
    {
        count += submesh.indices.size() / 3;
    }
    return count;
}

const assetmeta::ModelMaterialSlot* FindSlot(const assetmeta::ModelImportSettings& import, const ImportSlotKey& key)
{
    const auto found = std::find_if(import.m_materials.begin(), import.m_materials.end(),
                                    [&key](const assetmeta::ModelMaterialSlot& slot) {
                                        return slot.m_isUnnamed == !key.name && slot.m_name == key.name.value_or("") &&
                                               slot.m_occurrence == key.occurrence;
                                    });
    return found != import.m_materials.end() ? &*found : nullptr;
}

// What the mesh says of its slots, for the key of the cache.
std::string Describe(const std::vector<MeshSlot>& slots)
{
    std::string text;
    for (const MeshSlot& slot : slots)
    {
        text += std::to_string(slot.material.m_value) + ":" + std::to_string(slot.name.size()) + ":" + slot.name;
    }
    return text;
}

// The geometry: tangents, LODs and clusters, which is the slow part of a model.
std::optional<CookedAsset> BuildMesh(ImportedModel& model, const std::vector<MeshSlot>& slots,
                                     const CookSettings& settings, CookReport& report)
{
    if (!TangentGenerator::Generate(model))
    {
        report.AddError("MikkTSpace could not generate the tangents");
        return std::nullopt;
    }
    MeshData mesh = MeshBuilder::Build(model);
    if (mesh.lods.front().submeshes.empty())
    {
        report.AddError("the model has no triangle with area");
        return std::nullopt;
    }
    LodGenerator::Generate(mesh, settings);
    mesh.clusters = ClusterBuilder::Build(mesh.lods.front(), settings.clusters);
    CookedAsset asset;
    if (mesh.clusters.IsEmpty() && settings.clusters.isEnabled &&
        TriangleCount(mesh.lods.front()) >= settings.clusters.minTriangles)
    {
        asset.warnings.emplace_back("the hierarchy of clusters could not be built: the mesh has only its LODs");
    }
    asset.bytes = MeshWriter::Write(mesh, slots);
    return asset;
}

} // namespace

std::optional<CookedModel> ModelCooker::Cook(const std::filesystem::path& sourceRoot, const SourceFile& source,
                                             const std::string& identity, const CookSettings& settings,
                                             const assetmeta::ModelImportSettings* external,
                                             std::vector<std::byte> settingsKey, const CookCache& cache,
                                             TextureLibrary& textures, CookReport& report)
{
    std::optional<ImportedModel> model = SceneImporter::Import(sourceRoot, source, settings, report);
    if (!model)
    {
        return std::nullopt;
    }

    // "Dir/Hero" gives "Dir/Hero.rmesh" and "Dir/Hero/<material>.rmat".
    CookedModel cooked;
    std::vector<core::AssetId> dependencies;
    MaterialTextureResolver resolver(textures, source.relativePath, identity, source.format, model->embedded);
    std::vector<std::string> usedNames;
    std::vector<MeshSlot> slots;
    for (std::size_t i = 0; i < model->parts.size(); ++i)
    {
        const std::optional<ImportedMaterial>& material = model->parts[i].material;
        MeshSlot slot;
        if (external != nullptr)
        {
            const assetmeta::ModelMaterialSlot* const assigned = FindSlot(*external, model->parts[i].key);
            if (assigned == nullptr)
            {
                report.AddWarning("the slot of the material \"" + model->parts[i].key.name.value_or("") +
                                  "\" is not in the .rmeta: it has the default material. Import the model again");
            }
            else if (!assigned->m_material.empty())
            {
                slot.material = core::AssetId::FromPath(assigned->m_material);
                dependencies.push_back(slot.material);
                cooked.assignedMaterials.push_back(assigned->m_material);
            }
            if (material)
            {
                slot.name = material->name;
            }
        }
        else if (material)
        {
            const std::string fileName = LogicalPath::UniqueFileName(material->name, material->sourceIndex, usedNames);
            PendingMaterial pending;
            pending.path = identity + "/" + fileName + ".rmat";
            pending.source = source.relativePath;
            pending.material = ImportedMaterialDescriber::Describe(*material);
            pending.textures = resolver.Resolve(*material, report);
            slot.material = core::AssetId::FromPath(pending.path);
            slot.name = material->name;
            dependencies.push_back(slot.material);
            cooked.materials.push_back(std::move(pending));
        }
        slots.push_back(std::move(slot));
    }
    std::sort(dependencies.begin(), dependencies.end());
    dependencies.erase(std::unique(dependencies.begin(), dependencies.end()), dependencies.end());

    CookCacheRecord record;
    record.path = identity + ".rmesh";
    record.type = core::AssetType::Mesh;
    record.formatVersion = core::MeshFormat::kVersion;
    record.cookVersion = CookVersions::kMesh;
    record.inputs = model->inputs;
    record.settings = std::move(settingsKey);
    record.context = Describe(slots);
    std::optional<CookedAsset> mesh = cache.Find(record);
    report.AddCacheResult(mesh.has_value());
    if (!mesh)
    {
        mesh = BuildMesh(*model, slots, settings, report);
        if (!mesh)
        {
            return std::nullopt;
        }
        mesh->path = record.path;
        mesh->type = record.type;
        mesh->dependencies = std::move(dependencies);
        cache.Store(record, *mesh);
    }
    for (const std::string& warning : mesh->warnings)
    {
        report.AddWarning(warning);
    }
    mesh->source = source.relativePath;
    mesh->needsDefaultMaterial = std::any_of(slots.begin(), slots.end(), [](const MeshSlot& slot) {
        return slot.material == core::AssetId{};
    });
    cooked.mesh = std::move(*mesh);
    return cooked;
}

} // namespace reality::cooker
