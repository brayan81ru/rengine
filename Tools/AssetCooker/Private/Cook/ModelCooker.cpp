#include <Cook/ModelCooker.h>

#include <Import/SceneImporter.h>
#include <Material/MaterialWriter.h>
#include <Mesh/LodGenerator.h>
#include <Mesh/MeshBuilder.h>
#include <Mesh/MeshWriter.h>
#include <Mesh/TangentGenerator.h>
#include <Output/LogicalPath.h>

#include <RealityCore/Formats/AssetId.h>

#include <algorithm>
#include <string>
#include <utility>

namespace reality::cooker
{

std::vector<CookedAsset> ModelCooker::Cook(const std::filesystem::path& sourceRoot, const SourceFile& source,
                                           const CookSettings& settings, CookReport& report)
{
    std::optional<ImportedModel> model = SceneImporter::Import(sourceRoot, source, settings, report);
    if (!model)
    {
        return {};
    }
    if (!TangentGenerator::Generate(*model))
    {
        report.AddError("MikkTSpace could not generate the tangents");
        return {};
    }
    MeshData mesh = MeshBuilder::Build(*model);
    if (mesh.lods.front().submeshes.empty())
    {
        report.AddError("the model has no triangle with area");
        return {};
    }
    LodGenerator::Generate(mesh, settings);

    // "Dir/Hero.glb" gives "Dir/Hero.rmesh" and "Dir/Hero/<material>.rmat".
    const std::string stem = source.relativePath.substr(0, source.relativePath.find_last_of('.'));

    std::vector<CookedAsset> assets;
    CookedAsset meshAsset;
    meshAsset.path = stem + ".rmesh";
    meshAsset.type = core::AssetType::Mesh;

    std::vector<std::string> usedNames;
    std::vector<MeshSlot> slots;
    for (std::size_t i = 0; i < model->parts.size(); ++i)
    {
        const std::optional<ImportedMaterial>& material = model->parts[i].material;
        MeshSlot slot;
        if (material)
        {
            const std::string fileName = LogicalPath::UniqueFileName(material->name, material->sourceIndex, usedNames);
            CookedAsset asset;
            asset.path = stem + "/" + fileName + ".rmat";
            asset.type = core::AssetType::Material;
            asset.bytes = MaterialWriter::Write(*material);
            slot.material = core::AssetId::FromPath(asset.path);
            slot.name = material->name;
            meshAsset.dependencies.push_back(slot.material);
            assets.push_back(std::move(asset));
        }
        slots.push_back(std::move(slot));
    }
    std::sort(meshAsset.dependencies.begin(), meshAsset.dependencies.end());
    meshAsset.dependencies.erase(std::unique(meshAsset.dependencies.begin(), meshAsset.dependencies.end()),
                                 meshAsset.dependencies.end());

    meshAsset.bytes = MeshWriter::Write(mesh, slots);
    assets.push_back(std::move(meshAsset));
    return assets;
}

} // namespace reality::cooker
