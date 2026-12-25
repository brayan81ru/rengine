#include "AllocationCounter.h"
#include "EditedSceneFixture.h"
#include "ScopedTempDirectory.h"

#include <RealityCore/Platform/FileSystem.h>
#include <RealityCore/Threading/ThreadPool.h>
#include <RealityEditor/Assets/AssetAuthoring.h>
#include <RealityEditor/Assets/AssetCatalog.h>
#include <RealityEditor/Assets/AssetListing.h>
#include <RealityEditor/Assets/AssetPicker.h>
#include <RealityEditor/Commands/SceneEditState.h>
#include <RealityEditor/Scene/SceneOperations.h>
#include <RealityEngine/RenderBridge/MeshComponent.h>

#include <doctest/doctest.h>

#include <fstream>
#include <string>

using namespace reality;
using namespace reality::editor;

namespace
{

AssetCatalogDesc Desc(const ScopedTempDirectory& directory)
{
    AssetCatalogDesc desc;
    desc.m_roots.push_back({directory.GetPath(), {}});
    return desc;
}

const AssetCatalogEntry* FindPath(const AssetCatalog& catalog, std::string_view path)
{
    for (const AssetCatalogEntry& entry : catalog.GetData().m_entries)
    {
        if (entry.m_path == path)
        {
            return &entry;
        }
    }
    return nullptr;
}

} // namespace

TEST_CASE("Assets: a moved source keeps its id, a copy gets another and a missing one shows its id")
{
    ScopedTempDirectory directory;
    core::ThreadPool workers(2);
    REQUIRE(core::FileSystem::CreateDirectories(directory.GetPath() / "Props"));
    REQUIRE(core::FileSystem::WriteText(directory.GetPath() / "Props" / "Crate.glb", "x"));

    AssetCatalog catalog(Desc(directory), workers);
    catalog.Wait();
    const AssetCatalogEntry* crate = FindPath(catalog, "Props/Crate.glb");
    REQUIRE(crate != nullptr);
    const core::AssetId id = crate->m_id;
    CHECK(id == core::AssetId::FromPath("Props/Crate.rmesh"));
    CHECK(std::filesystem::exists(directory.GetPath() / "Props" / "Crate.glb.rmeta"));

    REQUIRE(core::FileSystem::CreateDirectories(directory.GetPath() / "Village"));
    for (const char* name : {"Crate.glb", "Crate.glb.rmeta"})
    {
        std::filesystem::rename(directory.GetPath() / "Props" / name, directory.GetPath() / "Village" / name);
    }
    for (const char* name : {"Crate.glb", "Crate.glb.rmeta"})
    {
        std::filesystem::copy_file(directory.GetPath() / "Village" / name, directory.GetPath() / "Props" / name);
    }
    std::filesystem::remove(directory.GetPath() / "Props" / "Crate.glb");
    std::filesystem::remove(directory.GetPath() / "Props" / "Crate.glb.rmeta");
    catalog.Refresh();
    catalog.Wait();
    REQUIRE(catalog.Find(id) != nullptr);
    CHECK(catalog.Find(id)->m_path == "Village/Crate.glb");

    // A copy made with its .rmeta.
    for (const char* name : {"Crate.glb", "Crate.glb.rmeta"})
    {
        std::filesystem::copy_file(directory.GetPath() / "Village" / name, directory.GetPath() / "Props" / name);
    }
    catalog.Refresh();
    catalog.Wait();
    CHECK(catalog.GetData().m_warnings.size() == 1);
    REQUIRE(FindPath(catalog, "Village/Crate.glb") != nullptr);
    CHECK(FindPath(catalog, "Village/Crate.glb")->m_id != FindPath(catalog, "Props/Crate.glb")->m_id);

    char text[64];
    AssetPicker::Describe(catalog, core::AssetId{0x1234}, text, sizeof(text));
    CHECK(std::string(text) == "Missing 0x0000000000001234");
}

TEST_CASE("Assets: materials and instances are created with their .rmeta and never replace a file")
{
    ScopedTempDirectory directory;
    core::ThreadPool workers(1);
    const AssetCatalogDesc desc = Desc(directory);
    CHECK(AssetAuthoring::CreateFolder(desc, "", "Materials").empty());
    CHECK(AssetAuthoring::CreateMaterial(desc, "Materials", "Red").empty());
    CHECK_FALSE(AssetAuthoring::CreateMaterial(desc, "Materials", "Red").empty());
    CHECK_FALSE(AssetAuthoring::CreateMaterial(desc, "Materials", "../Red").empty());
    CHECK(AssetAuthoring::CreateMaterialInstance(desc, "Materials", "Dark", "Materials/Red.rmat").empty());

    AssetCatalog catalog(desc, workers);
    catalog.Wait();
    CHECK(catalog.GetData().m_warnings.empty());
    CHECK(catalog.Find(core::AssetId::FromPath("Materials/Red.rmat")) != nullptr);
    CHECK(catalog.Find(core::AssetId::FromPath("Materials/Dark.rmat")) != nullptr);
}

TEST_CASE("Assets: 10 000 are scanned off the Game Thread and listing them again does not allocate")
{
    ScopedTempDirectory directory;
    core::ThreadPool workers(2);
    for (int i = 0; i < 10000; ++i)
    {
        const std::string name = "Rock" + std::to_string(i) + ".png";
        std::filesystem::path file = directory.GetPath() / name;
        REQUIRE(static_cast<bool>(std::ofstream(file) << 'x'));
        file += ".rmeta";
        REQUIRE(static_cast<bool>(std::ofstream(file)
                                  << "{\"version\":1,\"identity\":\"Rock" << i
                                  << "\",\"importer\":\"Texture\",\"importerVersion\":1}"));
    }
    AssetCatalog catalog(Desc(directory), workers);
    catalog.Update(); // Returns at once.
    catalog.Wait();
    AssetListing listing;
    AssetQuery query;
    const auto& items = listing.Update(catalog.GetData(), catalog.GetGeneration(), query);
    REQUIRE(items.size() == 10000);
    CHECK(catalog.GetData().m_entries[items[2].m_index].m_name == "Rock2");

    const std::size_t before = AllocationCounter::GetCount();
    catalog.Update();
    static_cast<void>(listing.Update(catalog.GetData(), catalog.GetGeneration(), query));
    CHECK(AllocationCounter::GetCount() == before);
}

TEST_CASE_FIXTURE(EditedSceneFixture, "Assets: adding a mesh and assigning another one are undone and done again")
{
    SceneEditState state(*this);
    const core::AssetId first = core::AssetId::FromPath("A.rmesh");
    const core::AssetId second = core::AssetId::FromPath("B.rmesh");
    const engine::SceneEntityId id = SceneOperations(state).CreateMesh(first, "Rock", {1.0, 0.0, 2.0});
    REQUIRE(id.m_value != 0);
    const auto mesh = [this, id] {
        return scene.world.GetRegistry().get<engine::MeshComponent>(scene.ids.Find(id)).m_mesh;
    };

    // What the asset field does.
    const PropertyHandle property(state.GetSource("MeshComponent"), {PropertyObject::Of(id)},
                                  {"MeshComponent", "Mesh"});
    PropertyValue value = property.GetSource().ReadDefault(property.GetAddress());
    REQUIRE(value.Get<core::AssetId>() != nullptr);
    *value.Get<core::AssetId>() = second;
    CHECK(state.GetSession().SetOnce(property, value) == PropertyWriteResult::Success);
    CHECK(mesh() == second);
    CHECK(state.Undo());
    CHECK(mesh() == first);
    CHECK(state.Redo());
    CHECK(mesh() == second);
    CHECK(state.Undo());
    CHECK(state.Undo());
    CHECK(scene.ids.Find(id) == engine::kNullEntity);
}
