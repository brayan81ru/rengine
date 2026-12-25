#include "MaterialProject.h"
#include "SerializationFixture.h"

#include <RealityCore/Assets/LooseAssetSource.h>
#include <RealityCore/Threading/ThreadPool.h>
#include <RealityEditor/Assets/AssetContents.h>
#include <RealityEditor/Assets/AssetFileOperations.h>
#include <RealityEditor/Assets/AssetFileTransaction.h>
#include <RealityEditor/Assets/AssetUsers.h>
#include <RealityEngine/Serialization/SceneData.h>
#include <RealityEngine/Serialization/SceneSerializer.h>

#include <algorithm>
#include <map>

using namespace reality;
using namespace reality::editor;
namespace fs = std::filesystem;

namespace
{

// MaterialProject with an OBJ, its .mtl and texture, and a scene that uses the mesh and a material.
struct FileProject : MaterialProject
{
    FileProject()
    {
        REQUIRE(core::FileSystem::CreateDirectories(sources / "Models"));
        REQUIRE(core::FileSystem::CreateDirectories(sources / "Scenes"));
        fs::copy_file(sources / "Textures" / "Checker.png", sources / "Models" / "Quad.png");
        Write("Models/Quad.obj", "mtllib Quad.mtl\nv 0 0 0\nv 1 0 0\nv 0 1 0\nvt 0 0\nvt 1 0\nvt 0 1\nvn 0 0 1\n"
                                 "usemtl Surface\nf 1/1/1 2/2/1 3/3/1\n");
        Write("Models/Quad.mtl", "newmtl Surface\nKd 1 1 1\nmap_Kd Quad.png\n");
        engine::SceneData scene;
        scene.m_dependencies = {core::AssetId::FromPath("Models/Quad.rmesh"),
                                core::AssetId::FromPath("Materials/Blue.rmat")};
        SerializationTypes types;
        const std::vector<std::byte> bytes =
            engine::SceneSerializer(types.types).Write(scene, core::AssetType::Scene);
        REQUIRE(core::FileSystem::WriteBinary(sources / "Scenes" / "Room.rscene", bytes));
        Cook();
    }

    // Each cooked asset with those that it uses.
    std::map<std::string, std::vector<std::uint64_t>> References() const
    {
        core::AssetLoadError error = core::AssetLoadError::None;
        const auto source = core::LooseAssetSource::Open(cooked, error);
        REQUIRE(source != nullptr);
        std::map<std::string, std::vector<std::uint64_t>> references;
        for (const core::ManifestEntry& entry : source->GetManifest().GetEntries())
        {
            auto& used = references[std::string(source->GetManifest().GetPath(entry))];
            for (const core::AssetId id : source->GetManifest().GetDependencies(entry))
            {
                used.push_back(id.m_value);
            }
        }
        return references;
    }

    bool Has(const char* path) const { return fs::exists(sources / path); }
};

} // namespace

TEST_CASE("Asset files: moving and renaming keeps every reference of scenes, materials and models")
{
    FileProject project;
    const auto before = project.References();
    const AssetCatalogDesc desc = project.CatalogDesc();

    const std::vector<std::string> model{"Models/Quad.obj"};
    REQUIRE(core::FileSystem::CreateDirectories(project.sources / "Moved"));
    CHECK(AssetFileOperations::Move(desc, model, "Moved") == "");
    CHECK(project.Has("Moved/Quad.obj.rmeta"));
    CHECK(project.Has("Moved/Quad.mtl"));
    CHECK_FALSE(project.Has("Models/Quad.mtl"));
    CHECK(AssetFileOperations::Rename(desc, "Textures/Checker.png", "Grid") == "");
    CHECK(project.Has("Textures/Grid.png.rmeta"));
    const std::vector<std::string> folder{"Materials"};
    CHECK(AssetFileOperations::Move(desc, folder, "Moved") == "");
    CHECK(AssetFileOperations::Rename(desc, "Scenes", "Levels") == "");
    CHECK(AssetFileOperations::Rename(desc, "Levels/Room.rscene", "Hall") == "");

    project.Cook();
    CHECK(project.References() == before);
}

TEST_CASE("Asset files: users of an asset, with what a model gives, and a copy with its own identity")
{
    FileProject project;
    core::ThreadPool workers(2);
    AssetCatalog catalog(project.CatalogDesc(), workers);
    catalog.Wait();

    AssetUsers users;
    std::string error;
    REQUIRE(users.Read(project.cooked, error));
    const std::vector<core::AssetId> paint{core::AssetId::FromPath("Materials/Paint.rmat")};
    CHECK(users.Find(paint) == std::vector<core::AssetId>{core::AssetId::FromPath("Materials/Blue.rmat")});

    // The model, its mesh and material: only the scene is outside of them. Its texture is another source.
    const std::vector<std::string> model{"Models/Quad.obj"};
    std::vector<core::AssetId> ids;
    for (const AssetCatalogEntry* const entry : AssetContents::Find(catalog.GetData(), model))
    {
        ids.push_back(entry->m_id);
    }
    CHECK(ids.size() >= 2);
    CHECK(users.Find(ids) == std::vector<core::AssetId>{core::AssetId::FromPath("Scenes/Room.rscene")});

    std::string copy;
    CHECK(AssetFileOperations::Duplicate(catalog.GetDesc(), "Materials/Paint.rmaterial", copy) == "");
    CHECK(copy == "Materials/Paint 2.rmaterial");
    std::string folder;
    CHECK(AssetFileOperations::Duplicate(catalog.GetDesc(), "Models", folder) == "");
    CHECK(folder == "Models 2");
    CHECK(project.Has("Models 2/Quad.mtl"));
    catalog.Refresh();
    catalog.Wait();
    CHECK(catalog.GetData().m_warnings.empty()); // No identity is repeated.
    CHECK(FindAsset(catalog, "Materials/Paint.rmat").m_path == "Materials/Paint.rmaterial");
    CHECK(FindAsset(catalog, "Materials/Paint 2.rmat").m_path == copy);
    CHECK(FindAsset(catalog, "Models 2/Quad.rmesh").m_path == "Models 2/Quad.obj");
    project.Cook();
}

TEST_CASE("Asset files: deleting goes to the trash, and nothing outside of the project or replaced")
{
    FileProject project;
    const AssetCatalogDesc desc = project.CatalogDesc();
    const fs::path trash = project.directory.GetPath() / "Trash";
    fs::copy_file(project.sources / "Models" / "Quad.obj", project.sources / "Models" / "Other.obj");

    // The .mtl that another .obj names stays.
    const std::vector<std::string> first{"Models/Quad.obj"};
    CHECK(AssetFileOperations::Delete(desc, first, trash) == "");
    CHECK_FALSE(project.Has("Models/Quad.obj"));
    CHECK(fs::exists(trash / "1" / "Models" / "Quad.obj"));
    CHECK(project.Has("Models/Quad.mtl"));
    const std::vector<std::string> second{"Models/Other.obj"};
    CHECK(AssetFileOperations::Delete(desc, second, trash) == "");
    CHECK(fs::exists(trash / "2" / "Models" / "Quad.mtl"));

    REQUIRE(core::FileSystem::WriteText(project.directory.GetPath() / "Outside.png", "x"));
    for (const char* const path : {"../Outside.png", "Engine/Sky/DefaultSky.dds", "", "Missing.png", "Materials/.."})
    {
        const std::vector<std::string> paths{path};
        CHECK(AssetFileOperations::Delete(desc, paths, trash) != "");
        CHECK(AssetFileOperations::Rename(desc, path, "New") != "");
    }
    CHECK(fs::exists(project.directory.GetPath() / "Outside.png"));
    CHECK(AssetFileOperations::Rename(desc, "Textures/Checker.png", "../Checker") != "");
    CHECK(AssetFileOperations::Rename(desc, "Materials", "Engine") != "");

    // All or nothing: the second one is taken in the destination, so the first one stays too.
    REQUIRE(core::FileSystem::CreateDirectories(project.sources / "Full"));
    project.Write("Full/Paint.rmaterial", "{}");
    const std::vector<std::string> both{"Materials/Blue.rmatinst", "Materials/Paint.rmaterial"};
    CHECK(AssetFileOperations::Move(desc, both, "Full") != "");
    CHECK(project.Has("Materials/Blue.rmatinst"));
    CHECK_FALSE(project.Has("Materials/Blue.rmatinst.rmeta")); // It had none.
    CHECK_FALSE(project.Has("Full/Blue.rmatinst"));
    CHECK_FALSE(project.Has("Full/Blue.rmatinst.rmeta"));
    CHECK(AssetFileOperations::Rename(desc, "Materials/Blue.rmatinst", "blue") == ""); // Only the case.
    const std::vector<std::string> materials{"Materials"};
    CHECK(AssetFileOperations::Move(desc, materials, "Materials") != "");
}

TEST_CASE("Asset files: a change that fails halfway is undone")
{
    ScopedTempDirectory directory;
    const fs::path source = directory.GetPath() / "A.png";
    REQUIRE(core::FileSystem::WriteText(source, "image"));
    {
        AssetFileTransaction files;
        CHECK(files.Write(directory.GetPath() / "A.png.rmeta", "meta"));
        CHECK(files.CreateDirectories(directory.GetPath() / "New" / "Sub"));
        CHECK(files.Move(source, directory.GetPath() / "New" / "Sub" / "A.png"));
        CHECK_FALSE(files.Move(directory.GetPath() / "Missing", directory.GetPath() / "New" / "B"));
        CHECK_FALSE(files.GetError().empty());
        CHECK_FALSE(files.Write(directory.GetPath() / "Late.txt", "x"));
    }
    CHECK(fs::exists(source));
    CHECK_FALSE(fs::exists(directory.GetPath() / "A.png.rmeta"));
    CHECK_FALSE(fs::exists(directory.GetPath() / "New"));
}
