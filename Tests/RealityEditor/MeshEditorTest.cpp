#include "MaterialProject.h"

#include <RealityAssetMeta/AssetMetaTypes.h>
#include <RealityAssetMeta/CookPolicy.h>
#include <RealityCore/Assets/MeshView.h>
#include <RealityCore/Reflection/PropertyMetadata.h>
#include <RealityCore/Reflection/TypeInfo.h>
#include <RealityCore/Reflection/TypeRegistry.h>
#include <RealityCore/Threading/ThreadPool.h>
#include <RealityEditor/Assets/AssetMetaDocument.h>
#include <RealityEditor/Commands/PropertyOverrideCommand.h>
#include <RealityEditor/Import/CookQueue.h>
#include <RealityEditor/Mesh/MeshFacts.h>
#include <RealityEditor/Mesh/MeshMaterialSlots.h>
#include <RealityEditor/Properties/PropertyHandle.h>

#include <doctest/doctest.h>

#include <chrono>
#include <thread>

using namespace reality;
using namespace reality::editor;

namespace
{

// The project of the materials with a model of one material.
struct Fixture
{
    Fixture()
    {
        const std::filesystem::path props = std::filesystem::path(REALITY_PROJECT_DIR) / "Assets" / "Props";
        REQUIRE(core::FileSystem::CreateDirectories(project.sources / "Props"));
        std::filesystem::copy_file(props / "Crate.glb", project.sources / "Props" / "Crate.glb");
        project.Cook();
        assetmeta::AssetMetaTypes::Register(types);
        types.Freeze();
    }

    MeshFacts ReadFacts() const
    {
        const auto bytes = core::FileSystem::ReadBinary(project.cooked / "Props" / "Crate.rmesh");
        REQUIRE(bytes);
        core::MeshView mesh;
        REQUIRE(core::MeshView::Open(*bytes, mesh) == core::AssetReadResult::Success);
        MeshFacts facts = MeshFacts::Read(mesh);
        REQUIRE(facts.m_lods.size() == mesh.GetLods().size());
        CHECK(facts.m_lods.front().m_triangles == mesh.GetLods().front().m_indexCount / 3);
        CHECK(facts.m_lods.front().m_vertices == mesh.GetLods().front().m_vertexCount);
        CHECK(facts.m_slots.size() == mesh.GetMaterialSlots().size());
        CHECK(facts.m_clusters == mesh.GetClusters().m_clusters.size());
        CHECK_FALSE(facts.m_bounds.IsEmpty());
        return facts;
    }

    std::unique_ptr<AssetMetaDocument> Open() const
    {
        const std::string paths[] = {"Props/Crate.glb"};
        std::vector<std::string> errors;
        auto document = AssetMetaDocument::Open(types, project.sources, paths, assetmeta::CookPolicy{}, errors);
        REQUIRE(document);
        return document;
    }

    MaterialProject project;
    core::TypeRegistry types;
    core::ThreadPool workers{2};
};

void CheckDescribed(const core::TypeInfo& type)
{
    for (const core::PropertyInfo& property : type.m_properties)
    {
        INFO(property.m_name);
        CHECK(property.m_metadata.contains(core::PropertyMetadata::kDisplayName));
        CHECK(property.m_metadata.contains(core::PropertyMetadata::kTooltip));
    }
}

} // namespace

TEST_CASE("MeshEditor: the LOD and meshlet settings have metadata, undo, and change the cooked mesh")
{
    Fixture fixture;
    const auto document = fixture.Open();
    AssetMetaPropertySource& source = document->GetSource();
    CheckDescribed(*source.Describe({"Cook", {}}).m_type);
    CheckDescribed(*source.Describe({"Cook", "Clusters"}).m_type);

    const std::size_t before = fixture.ReadFacts().m_lods.size();
    const std::vector<PropertyObject> objects{document->GetAssets().front().m_object};
    const PropertyHandle count(source, objects, {"Cook", "LodCount"});
    document->GetHistory().Push("Override", std::make_unique<PropertyOverrideCommand>(
                                                source, source, count.GetAddress(), objects, true));
    PropertyValue value = source.Read(objects.front(), count.GetAddress());
    REQUIRE(value.Get<std::uint32_t>() != nullptr);
    *value.Get<std::uint32_t>() = 1;
    CHECK(document->GetSession().SetOnce(count, value) == PropertyWriteResult::Success);
    CHECK(document->GetHistory().Undo());
    CHECK(document->GetHistory().Undo());
    CHECK_FALSE(document->IsModified());
    CHECK(document->GetHistory().Redo());
    CHECK(document->GetHistory().Redo());

    std::vector<std::string> errors;
    CHECK(document->Apply(errors).size() == 1);
    fixture.project.Cook();
    CHECK(fixture.ReadFacts().m_lods.size() == 1);
    CHECK(before >= 1);
}

TEST_CASE("MeshEditor: the materials are extracted, and a slot is reassigned with undo")
{
    Fixture fixture;
    {
        const auto embedded = fixture.Open();
        CHECK_FALSE(MeshMaterialSlots::Assign(*embedded, fixture.ReadFacts(), 0, nullptr));
    }
    CookQueue queue({.m_cooker = *core::Paths::FromUtf8(REALITY_COOKER_EXECUTABLE),
                     .m_workDirectory = fixture.project.directory.GetPath() / "Work",
                     .m_roots = {{fixture.project.sources, {}}},
                     .m_platform = "windows"},
                    "");
    queue.ExtractMaterials("Props/Crate.glb");
    std::optional<CookResult> result;
    for (int i = 0; i < 60000 && !result; ++i)
    {
        result = queue.Update();
        std::this_thread::sleep_for(std::chrono::milliseconds(2));
    }
    REQUIRE(result);
    INFO((result->m_errors.empty() ? std::string() : result->m_errors.front()));
    REQUIRE(result->m_errors.empty());
    fixture.project.Cook();

    AssetCatalog catalog{fixture.project.CatalogDesc(), fixture.workers};
    catalog.Wait();
    const auto document = fixture.Open();
    const MeshFacts facts = fixture.ReadFacts();
    const assetmeta::ModelImportSettings* const settings = MeshMaterialSlots::GetImport(*document);
    REQUIRE(settings != nullptr);
    REQUIRE(settings->m_materialMode == assetmeta::ModelMaterialMode::External);
    REQUIRE_FALSE(facts.m_slots.empty());
    // The .rmeta and the cooked mesh say the same.
    const core::AssetId original = facts.m_slots.front().m_material;
    CHECK(MeshMaterialSlots::GetMaterial(*settings, facts, 0, catalog) == original);

    const AssetCatalogEntry& paint = FindAsset(catalog, "Materials/Paint.rmat");
    CHECK(MeshMaterialSlots::Assign(*document, facts, 0, &paint));
    CHECK(MeshMaterialSlots::GetMaterial(*settings, facts, 0, catalog) == paint.m_id);
    CHECK(document->GetHistory().Undo());
    CHECK_FALSE(document->GetHistory().CanUndo()); // A single step.
    CHECK(MeshMaterialSlots::GetMaterial(*MeshMaterialSlots::GetImport(*document), facts, 0, catalog) == original);
    CHECK(document->GetHistory().Redo());

    std::vector<std::string> errors;
    CHECK(document->Apply(errors).size() == 1);
    fixture.project.Cook();
    CHECK(fixture.ReadFacts().m_slots.front().m_material == paint.m_id);
}
