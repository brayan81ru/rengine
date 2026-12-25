#include "MemoryLogSink.h"
#include "ScopedLogSink.h"
#include "ScopedTempDirectory.h"

#include <RealityCore/CVar/CVar.h>
#include <RealityCore/Config/CVarIniFile.h>
#include <RealityCore/Config/IniDocument.h>
#include <RealityCore/Config/LogCategoryCVars.h>
#include <RealityCore/Config/ScalabilityController.h>
#include <RealityCore/Platform/FileSystem.h>
#include <RealityCore/Platform/Paths.h>

#include <doctest/doctest.h>

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

using namespace reality::core;

namespace
{

constexpr const char* kProfiles = "[Low]\nt.Size = 512\n"
                                  "[Medium]\nt.Size = 1024\n"
                                  "[High]\nt.Size = 2048\nt.Extra = 1\n"
                                  "[Epic]\nt.Size = 4096\nsys.Scalability.Profile = Low\n"
                                  "[Cinematic]\nt.Size = 8192\n";

} // namespace

TEST_CASE("Scalability: names")
{
    for (std::size_t i = 0; i < ScalabilityController::kProfileCount; ++i)
    {
        const auto profile = static_cast<ScalabilityProfile>(i);
        CHECK(ScalabilityController::FindByName(ScalabilityController::GetName(profile)) == profile);
    }
    CHECK(ScalabilityController::GetName(ScalabilityProfile::Cinematic) == "Cinematic");
    CHECK_FALSE(ScalabilityController::FindByName("low"));
}

TEST_CASE("Scalability: changing the profile updates the CVars, without leftovers")
{
    CVarRegistry registry;
    CVar<std::int32_t> size("t.Size", 1, "", CVarFlags::None, registry);
    CVar<std::int32_t> extra("t.Extra", 0, "", CVarFlags::None, registry);
    ScalabilityController controller(registry, IniDocument::Parse(kProfiles));
    CHECK(controller.GetProfile() == ScalabilityProfile::High);
    CHECK(size.Get() == 2048);
    CHECK(extra.Get() == 1);

    int changes = 0;
    const CVarSubscription subscription = registry.Subscribe(size, [&](const ICVar&) { ++changes; });

    controller.SetProfile(ScalabilityProfile::Low);
    CHECK(controller.GetProfile() == ScalabilityProfile::Low);
    CHECK(size.Get() == 512);
    CHECK(extra.Get() == 0);
    registry.DispatchChanges();
    registry.DispatchChanges();
    CHECK(changes == 1);

    // Through the CVar, as the console does: applied at the next dispatch.
    registry.SetFromText("sys.Scalability.Profile", "Cinematic", CVarLayer::Runtime);
    CHECK(size.Get() == 512);
    registry.DispatchChanges();
    CHECK(controller.GetProfile() == ScalabilityProfile::Cinematic);
    CHECK(size.Get() == 8192);
    registry.DispatchChanges();
    CHECK(changes == 2);
}

TEST_CASE("Scalability: user choices and project values survive a profile change")
{
    CVarRegistry registry;
    CVar<std::int32_t> size("t.Size", 1, "", CVarFlags::None, registry);
    CVar<std::int32_t> extra("t.Extra", 0, "", CVarFlags::None, registry);
    extra.Set(5, CVarLayer::Project);
    size.Set(100, CVarLayer::User);
    ScalabilityController controller(registry, IniDocument::Parse(kProfiles));
    CHECK(size.Get() == 100);
    CHECK(extra.Get() == 1);
    controller.SetProfile(ScalabilityProfile::Medium);
    CHECK(size.Get() == 100);
    CHECK(extra.Get() == 5);
    registry.Clear("t.Size", CVarLayer::User);
    CHECK(size.Get() == 1024);
}

TEST_CASE("Scalability: a profile cannot select a profile, and unknown names keep the last one")
{
    const auto sink = std::make_shared<MemoryLogSink>();
    const ScopedLogSink scoped(sink);
    CVarRegistry registry;
    CVar<std::int32_t> size("t.Size", 1, "", CVarFlags::None, registry);
    ScalabilityController controller(registry, IniDocument::Parse(kProfiles));
    CHECK(sink->m_entries.size() == 1u);

    controller.SetProfile(ScalabilityProfile::Epic);
    registry.DispatchChanges();
    CHECK(controller.GetProfile() == ScalabilityProfile::Epic);
    CHECK(size.Get() == 4096);

    registry.SetFromText("sys.Scalability.Profile", "Ultra", CVarLayer::Runtime);
    registry.DispatchChanges();
    CHECK(controller.GetProfile() == ScalabilityProfile::Epic);
    CHECK(size.Get() == 4096);
    CHECK(sink->m_entries.size() == 2u);
}

TEST_CASE("Scalability: missing sections are logged and behave as empty")
{
    const auto sink = std::make_shared<MemoryLogSink>();
    const ScopedLogSink scoped(sink);
    CVarRegistry registry;
    CVar<std::int32_t> size("t.Size", 1, "", CVarFlags::None, registry);
    const ScalabilityController controller(registry, IniDocument::Parse(""));
    CHECK(sink->m_entries.size() == ScalabilityController::kProfileCount);
    CHECK(size.Get() == 1);
}

TEST_CASE("Scalability: the chosen profile is saved and restored")
{
    const ScopedTempDirectory directory;
    const auto path = directory.GetPath() / "User.ini";
    {
        CVarRegistry registry;
        ScalabilityController controller(registry, IniDocument::Parse(kProfiles));
        controller.SetProfile(ScalabilityProfile::Medium);
        REQUIRE(CVarIniFile::Save(path, CVarLayer::User, registry));
    }
    CVarRegistry registry;
    CVar<std::int32_t> size("t.Size", 1, "", CVarFlags::None, registry);
    REQUIRE(CVarIniFile::Load(path, CVarLayer::User, registry) == ConfigLoadResult::Loaded);
    const ScalabilityController controller(registry, IniDocument::Parse(kProfiles));
    CHECK(controller.GetProfile() == ScalabilityProfile::Medium);
    CHECK(size.Get() == 1024);
}

TEST_CASE("Scalability: destroying the controller before saving keeps the chosen profile")
{
    const ScopedTempDirectory directory;
    const auto path = directory.GetPath() / "User.ini";
    REQUIRE(FileSystem::WriteText(path, "[CVars]\nsys.Scalability.Profile = Low\n"));
    CVarRegistry registry;
    REQUIRE(CVarIniFile::Load(path, CVarLayer::User, registry) == ConfigLoadResult::Loaded);
    {
        ScalabilityController controller(registry, IniDocument::Parse(kProfiles));
        CHECK(controller.SetProfile(ScalabilityProfile::Medium) == CVarSetResult::Applied);
    }
    REQUIRE(CVarIniFile::Save(path, CVarLayer::User, registry));
    CHECK(FileSystem::ReadText(path) == "[CVars]\nsys.Scalability.Profile = Medium\n");
}

TEST_CASE("Scalability: SetProfile replaces a Runtime choice but not the command line")
{
    CVarRegistry registry;
    CVar<std::int32_t> size("t.Size", 1, "", CVarFlags::None, registry);
    ScalabilityController controller(registry, IniDocument::Parse(kProfiles));

    registry.SetFromText("sys.Scalability.Profile", "Cinematic", CVarLayer::Runtime);
    registry.DispatchChanges();
    REQUIRE(size.Get() == 8192);
    CHECK(controller.SetProfile(ScalabilityProfile::Low) == CVarSetResult::Applied);
    CHECK(controller.GetProfile() == ScalabilityProfile::Low);
    CHECK(size.Get() == 512);
    CHECK(registry.GetActiveLayer("sys.Scalability.Profile") == CVarLayer::User);

    registry.SetFromText("sys.Scalability.Profile", "Epic", CVarLayer::CommandLine);
    registry.SetFromText("sys.Scalability.Profile", "Cinematic", CVarLayer::Runtime);
    CHECK(controller.SetProfile(ScalabilityProfile::Medium) == CVarSetResult::Shadowed);
    CHECK(controller.GetProfile() == ScalabilityProfile::Epic);
    CHECK(size.Get() == 4096);
    CHECK(registry.GetActiveLayer("sys.Scalability.Profile") == CVarLayer::CommandLine);
    const std::vector<CVarAssignment> user = registry.GetLayer(CVarLayer::User);
    REQUIRE(user.size() == 1u);
    CHECK(user[0].m_value == "Medium");

    CHECK(controller.SetProfile(static_cast<ScalabilityProfile>(200)) == CVarSetResult::InvalidValue);
    CHECK(registry.GetLayer(CVarLayer::User)[0].m_value == "Medium");
}

TEST_CASE("Scalability: the shipped .ini files are well formed and complete")
{
    const auto directory = Paths::FromUtf8(REALITY_CONFIG_DIR).value();
    const auto engine = FileSystem::ReadText(Paths::FromUtf8(REALITY_SAMPLE_SETTINGS_DIR).value() / "Engine.ini");
    const auto scalability = FileSystem::ReadText(directory / "Scalability.ini");
    REQUIRE(engine);
    REQUIRE(scalability);
    const IniDocument project = IniDocument::Parse(*engine);
    const IniDocument profiles = IniDocument::Parse(*scalability);
    CHECK(project.GetMalformedLines().empty());
    CHECK(profiles.GetMalformedLines().empty());
    CHECK(project.HasSection("CVars"));

    CVarRegistry registry;
    const LogCategoryCVars logCVars(registry);
    const ScalabilityController controller(registry, profiles);
    const auto checkNames = [&](const IniDocument& document, std::string_view section) {
        for (const IniDocument::Entry& entry : document.GetEntries(section))
        {
            // Those of the renderer, the RHI, the engine and the editor are of modules that Core does not know.
            if (entry.first.starts_with("r.") || entry.first.starts_with("sys.Editor.") ||
                entry.first.starts_with("sys.Project."))
            {
                continue;
            }
            CAPTURE(entry.first);
            CHECK(registry.Find(entry.first) != nullptr);
        }
    };
    checkNames(project, "CVars");
    for (std::size_t i = 0; i < ScalabilityController::kProfileCount; ++i)
    {
        const std::string_view name = ScalabilityController::GetName(static_cast<ScalabilityProfile>(i));
        // Its CVars are of modules that Core does not know: ScalabilityProfilesTest, of the renderer, checks them.
        CHECK(profiles.HasSection(name));
    }
}
