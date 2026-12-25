#include "ScopedTempDirectory.h"

#include <RealityAssetMeta/AssetMetaTypes.h>
#include <RealityCore/CVar/CVar.h>
#include <RealityCore/CVar/CVarRegistry.h>
#include <RealityCore/CVar/ICVar.h>
#include <RealityCore/Config/IniDocument.h>
#include <RealityCore/Platform/FileSystem.h>
#include <RealityCore/Project/ProjectLayout.h>
#include <RealityCore/Reflection/TypeRegistry.h>
#include <RealityCore/Threading/ThreadPool.h>
#include <RealityEditor/Deploy/CookPolicyDocument.h>
#include <RealityEditor/Deploy/ProfileUsageScan.h>
#include <RealityEditor/Project/EditorProject.h>
#include <RealityEditor/Project/ProjectSettingsDocument.h>
#include <RealityEditor/Project/RenderCapabilities.h>
#include <RealityEditor/Project/RenderSettingGroups.h>
#include <RealityEditor/Properties/PropertyHandle.h>
#include <RealityEngine/Application/FrameRenderer.h>
#include <RealityEngine/Project/ProjectSettings.h>
#include <RealityRHI/Device/DeviceCaps.h>

#include <doctest/doctest.h>

#include <cstdint>
#include <filesystem>
#include <map>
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

// The CVars of the renderer are registered by the code that draws, which a test without GPU only has to link.
void LinkRenderer()
{
    static volatile auto create = &engine::FrameRenderer::Create;
    static_cast<void>(create);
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

TEST_CASE("RenderSettings: every r.* CVar is grouped with help and limits, or is internal")
{
    LinkRenderer();
    const core::CVarRegistry& cvars = core::CVarRegistry::Get();
    std::map<std::string_view, int> times;
    for (const editor::RenderSettingGroup& group : editor::RenderSettingGroups::GetAll())
    {
        for (const std::span<const editor::RenderSetting> settings : {group.m_settings, group.m_advanced})
        {
            for (const editor::RenderSetting& setting : settings)
            {
                CAPTURE(setting.m_cvar);
                ++times[setting.m_cvar];
                const core::ICVar* const cvar = cvars.Find(setting.m_cvar);
                REQUIRE(cvar != nullptr);
                CHECK_FALSE(cvar->GetHelp().empty());
                CHECK(std::string_view(setting.m_label) != "");
                if (cvar->GetType() != core::CVarType::Int && cvar->GetType() != core::CVarType::Float)
                {
                    continue;
                }
                const core::CVarRange* const range = cvar->GetRange();
                REQUIRE(range != nullptr);
                const core::CVarValue standard = cvar->GetDefaultValue();
                const std::int32_t* const number = std::get_if<std::int32_t>(&standard);
                const double value = number != nullptr ? *number : std::get<float>(standard);
                CHECK(value >= range->m_min);
                CHECK(value <= range->m_max);
                for (const editor::RenderChoice& choice : setting.m_choices)
                {
                    CHECK(choice.m_value >= range->m_min);
                    CHECK(choice.m_value <= range->m_max);
                }
            }
        }
    }
    for (const core::ICVar* const cvar : cvars.GetAll())
    {
        const std::string_view name = cvar->GetName();
        if (!name.starts_with("r."))
        {
            continue;
        }
        CAPTURE(name);
        int count = times[name];
        for (const std::string_view internal : editor::RenderSettingGroups::GetInternal())
        {
            count += internal.ends_with('.') ? name.starts_with(internal) : name == internal;
        }
        CHECK(count == 1);
    }
    const auto profiles = core::FileSystem::ReadText(fs::path(REALITY_PROJECT_DIR) / ".." / ".." / "Config"
                                                     / "Scalability.ini");
    REQUIRE(profiles);
    for (const auto& [name, value] : core::IniDocument::Parse(*profiles).GetEntries("High"))
    {
        CAPTURE(name);
        CHECK(times[name] == 1);
    }
}

TEST_CASE("RenderSettings: a setting and the profile are edited, undone, redone and saved in the project")
{
    LinkRenderer();
    const ScopedTempDirectory temp;
    REQUIRE(core::FileSystem::CreateDirectories(temp.GetPath() / "ProjectSettings"));
    REQUIRE(core::FileSystem::WriteText(temp.GetPath() / "Project.rproject", "[Project]\nFormatVersion = 1\nName = T\n"));
    std::string error;
    const auto layout = core::ProjectLayout::Find(temp.GetPath(), {}, error);
    REQUIRE(layout);
    const auto project = editor::EditorProject::Open(*layout, editor::ProjectAccess::Edit, error);
    REQUIRE(project);
    core::CVarRegistry& cvars = core::CVarRegistry::Get();
    core::CVar<std::string> profile("sys.Scalability.Profile", "High", "Test double of the profile.");
    std::vector<std::string> errors;
    const auto document = editor::ProjectSettingsDocument::Open(*project, cvars, errors);
    REQUIRE(document);

    const editor::PropertyHandle size(document->GetSource(), {editor::PropertyObject{}},
                                      {"CVar/r.Shadows.CSM.Resolution", {}});
    const editor::PropertyDescription description = size.Describe();
    REQUIRE(description);
    CHECK(description.m_metadata->contains("DisplayName"));
    CHECK(description.m_metadata->contains("Min"));
    CHECK(description.m_metadata->contains("Max"));
    CHECK(description.m_metadata->contains("RenderChoices"));

    CHECK(document->SetCVar("r.Shadows.CSM.Resolution", core::CVarValue(4096)));
    CHECK(document->SetCVar("sys.Scalability.Profile", core::CVarValue(std::string("Epic"))));
    CHECK(document->GetHistory().Undo());
    CHECK_FALSE(document->GetData().m_cvars.contains("sys.Scalability.Profile"));
    CHECK(document->GetHistory().Redo());
    REQUIRE(document->Apply(errors));
    const std::string written = ReadFile(layout->GetConfigFile());
    CHECK(written.find("r.Shadows.CSM.Resolution = 4096") != std::string::npos);
    CHECK(written.find("sys.Scalability.Profile = Epic") != std::string::npos);
    CHECK(profile.Get() == "Epic");
    static_cast<void>(cvars.Clear("r.Shadows.CSM.Resolution", core::CVarLayer::Project));
    static_cast<void>(cvars.Clear("sys.Scalability.Profile", core::CVarLayer::Project));
}

TEST_CASE("RenderSettings: what the machine lacks is said")
{
    const rhi::DeviceCaps caps{};
    CHECK(editor::RenderCapabilities::GetMissing(editor::RenderNeed::None, caps) == nullptr);
    CHECK(editor::RenderCapabilities::GetMissing(editor::RenderNeed::MeshShaders, caps) != nullptr);
    CHECK(editor::RenderCapabilities::GetMissing(editor::RenderNeed::RayTracingEnabled, caps) != nullptr);
    CHECK(editor::RenderCapabilities::GetMissing(editor::RenderNeed::Anisotropy, caps) != nullptr);
}
