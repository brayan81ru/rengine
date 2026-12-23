#include <Cook/ModelCooker.h>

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

} // namespace

std::optional<CookedModel> ModelCooker::Cook(const std::filesystem::path& sourceRoot, const SourceFile& source,
                                             const CookSettings& settings, const ImportFile* importFile,
                                             TextureLibrary& textures, CookReport& report)
{
    std::optional<ImportedModel> model = SceneImporter::Import(sourceRoot, source, settings, report);
    if (!model)
    {
        return std::nullopt;
    }
    if (!TangentGenerator::Generate(*model))
    {
        report.AddError("MikkTSpace could not generate the tangents");
        return std::nullopt;
    }
    MeshData mesh = MeshBuilder::Build(*model);
    if (mesh.lods.front().submeshes.empty())
    {
        report.AddError("the model has no triangle with area");
        return std::nullopt;
    }
    LodGenerator::Generate(mesh, settings);
    mesh.clusters = ClusterBuilder::Build(mesh.lods.front(), settings.clusters);
    if (mesh.clusters.IsEmpty() && settings.clusters.isEnabled &&
        TriangleCount(mesh.lods.front()) >= settings.clusters.minTriangles)
    {
        report.AddWarning("the hierarchy of clusters could not be built: the mesh has only its LODs");
    }

    // "Dir/Hero.glb" gives "Dir/Hero.rmesh" and "Dir/Hero/<material>.rmat".
    const std::string stem = source.relativePath.substr(0, source.relativePath.find_last_of('.'));

    CookedModel cooked;
    CookedAsset& meshAsset = cooked.mesh;
    meshAsset.path = stem + ".rmesh";
    meshAsset.type = core::AssetType::Mesh;

    MaterialTextureResolver resolver(textures, source.relativePath, source.format, model->embedded);
    std::vector<std::string> usedNames;
    std::vector<MeshSlot> slots;
    for (std::size_t i = 0; i < model->parts.size(); ++i)
    {
        const std::optional<ImportedMaterial>& material = model->parts[i].material;
        MeshSlot slot;
        if (importFile != nullptr)
        {
            const ImportSlot* const assigned = importFile->Find(model->parts[i].key);
            if (assigned == nullptr)
            {
                report.AddWarning("the slot of the material \"" + model->parts[i].key.name.value_or("") +
                                  "\" is not in the .rimport: it has the default material. Import the model again");
            }
            else if (!assigned->material.empty())
            {
                slot.material = core::AssetId::FromPath(assigned->material);
                meshAsset.dependencies.push_back(slot.material);
                cooked.assignedMaterials.push_back(assigned->material);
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
            pending.path = stem + "/" + fileName + ".rmat";
            pending.material = ImportedMaterialDescriber::Describe(*material);
            pending.textures = resolver.Resolve(*material, report);
            slot.material = core::AssetId::FromPath(pending.path);
            slot.name = material->name;
            meshAsset.dependencies.push_back(slot.material);
            cooked.materials.push_back(std::move(pending));
        }
        slots.push_back(std::move(slot));
    }
    std::sort(meshAsset.dependencies.begin(), meshAsset.dependencies.end());
    meshAsset.dependencies.erase(std::unique(meshAsset.dependencies.begin(), meshAsset.dependencies.end()),
                                 meshAsset.dependencies.end());

    meshAsset.bytes = MeshWriter::Write(mesh, slots);
    return cooked;
}

} // namespace reality::cooker
