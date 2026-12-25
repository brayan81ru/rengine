#include "ScopedTempDirectory.h"

#include <RealityAssetMeta/AssetMetaTypes.h>
#include <RealityCore/CVar/CVar.h>
#include <RealityCore/CVar/CVarRegistry.h>
#include <RealityCore/Platform/FileSystem.h>
#include <RealityCore/Project/ProjectLayout.h>
#include <RealityCore/Reflection/TypeRegistry.h>
#include <RealityCore/Threading/ThreadPool.h>
#include <RealityEditor/Deploy/CookPolicyDocument.h>
#include <RealityEditor/Deploy/ProfileUsageScan.h>
#include <RealityEditor/Project/EditorProject.h>
#include <RealityEditor/Project/ProjectSettingsDocument.h>
#include <RealityEngine/Project/ProjectSettings.h>

#include <doctest/doctest.h>

#include <cstdint>
#include <filesystem>
#include <string>
#include <thread>
#include <vector>

using namespace reality;
namespace fs = std::filesystem;

namespace
{

std::string ReadFile(const fs::path& file)
{
    return core::FileSystem::ReadText(file).value_or(std::string());
}

} // namespace

TEST_CASE("Settings: Apply writes only what changed, keeps comments and never over a change in the disk")
{
    const ScopedTempDirectory temp;
    REQUIRE(core::FileSystem::CreateDirectories(temp.GetPath() / "ProjectSettings"));
    REQUIRE(core::FileSystem::WriteText(temp.GetPath() / "Project.rproject", "; p\n[Project]\nFormatVersion = 1\nName = T\n"));
    REQUIRE(core::FileSystem::WriteText(temp.GetPath() / "ProjectSettings" / "Engine.ini",
                                        "; engine\n[CVars]\n; scene\nsys.Project.StartupScene = A.rscene\nx.Unknown = 1\n"));
    REQUIRE(core::FileSystem::WriteText(temp.GetPath() / "ProjectSettings" / "Layers.ini", "; layers\n[Layers]\n3 = Water\n"));
    std::string error;
    const auto layout = core::ProjectLayout::Find(temp.GetPath(), {}, error);
    REQUIRE(layout);
    const auto project = editor::EditorProject::Open(*layout, editor::ProjectAccess::Edit, error);
    REQUIRE(project);
    static_cast<void>(engine::ProjectSettings::GetStartupScene()); // Links its CVar.
    core::CVarRegistry& cvars = core::CVarRegistry::Get();
    std::vector<std::string> errors;
    const auto document = editor::ProjectSettingsDocument::Open(*project, cvars, errors);
    REQUIRE(document);

    CHECK(document->SetCVar("sys.Project.StartupScene", core::CVarValue(std::string("B.rscene"))));
    CHECK(document->GetSource().Write({}, {"Layer/4", {}}, document->GetSource().Read({}, {"Layer/3", {}}))
          == editor::PropertyWriteResult::Rejected); // Repeated name.
    CHECK(document->AddTag("Enemy"));
    CHECK(document->GetHistory().Undo());
    CHECK_FALSE(document->GetData().m_tags.size() == 1);
    CHECK(document->GetHistory().Redo());
    static_cast<void>(project->GetTags().Add("FromInspector"));
    REQUIRE(document->Apply(errors));
    CHECK(ReadFile(layout->GetConfigFile())
          == "; engine\n[CVars]\n; scene\nsys.Project.StartupScene = B.rscene\nx.Unknown = 1\n");
    CHECK(ReadFile(layout->GetProjectFile()).starts_with("; p\n"));
    CHECK(ReadFile(layout->GetLayersFile()) == "; layers\n[Layers]\n3 = Water\n");
    CHECK(ReadFile(layout->GetTagsFile()) == "Enemy\nFromInspector\n");
    CHECK(engine::ProjectSettings::GetStartupScene() == "B.rscene");

    REQUIRE(core::FileSystem::WriteText(layout->GetTagsFile(), "Other\n"));
    CHECK(document->AddTag("Late"));
    CHECK_FALSE(document->Apply(errors));
    static_cast<void>(project->GetTags().Add("Later"));
    CHECK_FALSE(project->SaveTagsAndLayers());
    CHECK(ReadFile(layout->GetTagsFile()) == "Other\n");
    static_cast<void>(cvars.Clear("sys.Project.StartupScene", core::CVarLayer::Project));
}

TEST_CASE("Settings: profiles of Assets.rcook, their settings and who uses them")
{
    const ScopedTempDirectory temp;
    core::TypeRegistry types;
    assetmeta::AssetMetaTypes::Register(types);
    types.Freeze();
    const fs::path file = temp.GetPath() / "Assets.rcook";
    std::vector<std::string> errors;
    const auto document = editor::CookPolicyDocument::Open(types, file, errors);
    REQUIRE(document);

    CHECK_FALSE(document->CheckProfileName("a/b").empty());
    document->AddProfile("Demo", assetmeta::CookPlatform::Linux);
    CHECK_FALSE(document->CheckProfileName("demo").empty());
    editor::CookPolicyPropertySource& source = document->GetSource();
    const editor::PropertyAddress size{"Texture/Profile/Demo", "MaxDimension"};
    CHECK(source.IsReadOnly({}, size));
    source.SetOverridden({}, size, true);
    editor::PropertyValue value = source.Read({}, size);
    REQUIRE(value.Get<std::uint32_t>() != nullptr);
    *value.Get<std::uint32_t>() = 256;
    CHECK(source.Write({}, size, value) == editor::PropertyWriteResult::Success);
    CHECK_FALSE(fs::exists(file));
    REQUIRE(document->Apply(errors));
    CHECK(ReadFile(file).find("256") != std::string::npos);

    document->RenameProfile("Demo", "Small");
    CHECK(document->FindCurrentName("Demo") == "Small");
    CHECK(source.IsOverridden({}, {"Texture/Profile/Small", "MaxDimension"}));
    document->RemoveProfile("Small");
    CHECK(document->GetPolicy().m_layers.empty());
    CHECK(document->GetHistory().Undo());
    CHECK(document->GetHistory().Undo());
    CHECK_FALSE(document->IsModified());

    REQUIRE(core::FileSystem::WriteText(temp.GetPath() / "a.png.rmeta", R"({"version": 1, "importer": "Texture",
        "importerVersion": 1, "identity": "a", "profiles": {"Demo": {"MaxDimension": 64}}})"));
    core::ThreadPool workers(1);
    editor::ProfileUsageScan scan(types, workers);
    scan.Start(temp.GetPath(), "Demo");
    std::optional<editor::ProfileUsage> usage;
    while (!(usage = scan.Take()))
    {
        std::this_thread::yield();
    }
    CHECK(usage->m_sources == std::vector<std::string>{"a.png"});
}
