#include "MemoryLogSink.h"
#include "ScopedLogSink.h"
#include "ScopedTempDirectory.h"

#include <RealityCore/CVar/CVar.h>
#include <RealityCore/Config/ConfigSession.h>
#include <RealityCore/Config/ConfigSessionDesc.h>
#include <RealityCore/Config/ScalabilityController.h>
#include <RealityCore/Log/CoreLogCategories.h>
#include <RealityCore/Platform/FileSystem.h>

#include <doctest/doctest.h>

#include <chrono>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <string>
#include <vector>

using namespace reality::core;

namespace
{

constexpr const char* kProfiles = "[Low]\nt.Profile = 10\nt.Shared = 10\n"
                                  "[Medium]\nt.Profile = 20\n"
                                  "[High]\nt.Profile = 30\nt.Shared = 30\n"
                                  "[Epic]\nt.Profile = 40\n"
                                  "[Cinematic]\nt.Profile = 50\n";

// Sources in a temporary directory. The log level of LogCore is restored on destruction.
struct SessionFiles
{
    SessionFiles()
    {
        m_desc.m_projectFile = m_directory.GetPath() / "Engine.ini";
        m_desc.m_scalabilityFile = m_directory.GetPath() / "Scalability.ini";
        m_desc.m_userFile = m_directory.GetPath() / "User" / "User.ini";
        REQUIRE(FileSystem::WriteText(m_desc.m_projectFile, "[CVars]\n"));
        REQUIRE(FileSystem::WriteText(m_desc.m_scalabilityFile, kProfiles));
    }

    ~SessionFiles() { LogCore.SetMinLevel(m_level); }

    void WriteUser(const std::string& text) const
    {
        REQUIRE(FileSystem::CreateDirectories(m_desc.m_userFile.parent_path()));
        REQUIRE(FileSystem::WriteText(m_desc.m_userFile, text));
    }

    const LogLevel m_level = LogCore.GetMinLevel();
    const ScopedTempDirectory m_directory;
    ConfigSessionDesc m_desc;
};

} // namespace

TEST_CASE("ConfigSession: command line over User over Scalability over Project")
{
    SessionFiles files;
    REQUIRE(FileSystem::WriteText(files.m_desc.m_projectFile,
                                  "[CVars]\nt.Project = 1\nt.User = 1\nt.Line = 1\nt.Shared = 1\n"));
    files.WriteUser("[CVars]\nt.User = 2\nt.Line = 2\n");
    files.m_desc.m_arguments = {"--cvar", "t.Line=3"};

    CVarRegistry registry;
    CVar<std::int32_t> project("t.Project", 0, "", CVarFlags::None, registry);
    CVar<std::int32_t> user("t.User", 0, "", CVarFlags::None, registry);
    CVar<std::int32_t> line("t.Line", 0, "", CVarFlags::None, registry);
    CVar<std::int32_t> shared("t.Shared", 0, "", CVarFlags::None, registry);
    const ConfigSession session(registry, files.m_desc);

    CHECK(project.Get() == 1);
    CHECK(user.Get() == 2);
    CHECK(line.Get() == 3);
    CHECK(shared.Get() == 30);
    CHECK(session.GetScalability().GetProfile() == ScalabilityProfile::High);
}

TEST_CASE("ConfigSession: a CVar registered after the startup receives every source")
{
    SessionFiles files;
    REQUIRE(FileSystem::WriteText(files.m_desc.m_projectFile,
                                  "[CVars]\nt.Project = 1\nt.User = 1\nt.Line = 1\n"));
    files.WriteUser("[CVars]\nt.User = 2\nt.Line = 2\n");
    files.m_desc.m_arguments = {"--cvar", "t.Line=3"};

    CVarRegistry registry;
    const ConfigSession session(registry, files.m_desc);
    const CVar<std::int32_t> project("t.Project", 0, "", CVarFlags::None, registry);
    const CVar<std::int32_t> user("t.User", 0, "", CVarFlags::None, registry);
    const CVar<std::int32_t> line("t.Line", 0, "", CVarFlags::None, registry);
    const CVar<std::int32_t> profile("t.Profile", 0, "", CVarFlags::None, registry);

    CHECK(project.Get() == 1);
    CHECK(user.Get() == 2);
    CHECK(line.Get() == 3);
    CHECK(profile.Get() == 30);
}

TEST_CASE("ConfigSession: the chosen log level and profile survive a shutdown and a new startup")
{
    SessionFiles files;
    LogCore.SetMinLevel(LogLevel::Info);
    {
        files.m_desc.m_arguments = {"--cvar", "t.Line=3"};
        CVarRegistry registry;
        const CVar<std::int32_t> line("t.Line", 0, "", CVarFlags::None, registry);
        ConfigSession session(registry, files.m_desc);
        REQUIRE(registry.SetFromText("sys.Log.Core.Level", "Error", CVarLayer::User) == CVarSetResult::Applied);
        REQUIRE(session.GetScalability().SetProfile(ScalabilityProfile::Low) == CVarSetResult::Applied);
        registry.SetFromText("t.Line", "4", CVarLayer::Runtime);
        // No DispatchChanges and no explicit save: the destructor does it.
    }
    CHECK(FileSystem::ReadText(files.m_desc.m_userFile) ==
          "[CVars]\nsys.Log.Core.Level = Error\nsys.Scalability.Profile = Low\n");

    // Without this, the level left by the first session would make the check pass.
    LogCore.SetMinLevel(LogLevel::Info);
    files.m_desc.m_arguments.clear();
    CVarRegistry registry;
    const CVar<std::int32_t> profile("t.Profile", 0, "", CVarFlags::None, registry);
    const ConfigSession session(registry, files.m_desc);
    CHECK(LogCore.GetMinLevel() == LogLevel::Error);
    CHECK(session.GetScalability().GetProfile() == ScalabilityProfile::Low);
    CHECK(profile.Get() == 10);
}

TEST_CASE("ConfigSession: the command line decides the log level and profile without being saved")
{
    SessionFiles files;
    files.WriteUser("[CVars]\nsys.Log.Core.Level = Error\nsys.Scalability.Profile = Low\n");
    files.m_desc.m_arguments = {"--cvar", "sys.Log.Core.Level=Fatal", "--cvar", "sys.Scalability.Profile=Epic"};
    {
        CVarRegistry registry;
        const ConfigSession session(registry, files.m_desc);
        CHECK(LogCore.GetMinLevel() == LogLevel::Fatal);
        CHECK(session.GetScalability().GetProfile() == ScalabilityProfile::Epic);
    }
    CHECK(FileSystem::ReadText(files.m_desc.m_userFile) ==
          "[CVars]\nsys.Log.Core.Level = Error\nsys.Scalability.Profile = Low\n");
}

TEST_CASE("ConfigSession: values cleared by the program leave the file at shutdown")
{
    SessionFiles files;
    files.WriteUser("[CVars]\nsys.Log.Core.Level = Error\nsys.Scalability.Profile = Low\nt.Unknown = 1\n");
    {
        CVarRegistry registry;
        const ConfigSession session(registry, files.m_desc);
        registry.Clear("sys.Log.Core.Level", CVarLayer::User);
        registry.Clear("sys.Scalability.Profile", CVarLayer::User);
    }
    CHECK(FileSystem::ReadText(files.m_desc.m_userFile) == "[CVars]\nt.Unknown = 1\n");
}

TEST_CASE("ConfigSession: SaveUser writes pending changes and leaves an up to date file alone")
{
    SessionFiles files;
    CVarRegistry registry;
    CVar<std::int32_t> size("t.Size", 0, "", CVarFlags::None, registry);
    ConfigSession session(registry, files.m_desc);
    CHECK_FALSE(std::filesystem::exists(files.m_desc.m_userFile));

    size.Set(5, CVarLayer::User);
    CHECK(session.SaveUser());
    CHECK(FileSystem::ReadText(files.m_desc.m_userFile) == "[CVars]\nt.Size = 5\n");

    const auto past = std::filesystem::last_write_time(files.m_desc.m_userFile) - std::chrono::hours(1);
    std::filesystem::last_write_time(files.m_desc.m_userFile, past);
    const auto stamp = std::filesystem::last_write_time(files.m_desc.m_userFile);
    CHECK(session.SaveUser());
    CHECK(std::filesystem::last_write_time(files.m_desc.m_userFile) == stamp);
}

TEST_CASE("ConfigSession: an unreadable User file is never written")
{
    const auto sink = std::make_shared<MemoryLogSink>();
    const ScopedLogSink scoped(sink);
    SessionFiles files;
    // A directory in its place exists but cannot be read, on every platform.
    REQUIRE(FileSystem::CreateDirectories(files.m_desc.m_userFile));
    const std::string original = "[CVars]\nt.Size = 1\n";
    {
        CVarRegistry registry;
        CVar<std::int32_t> size("t.Size", 0, "", CVarFlags::None, registry);
        ConfigSession session(registry, files.m_desc);
        size.Set(5, CVarLayer::User);
        sink->m_entries.clear();
        CHECK_FALSE(session.SaveUser());
        REQUIRE(sink->m_entries.size() == 1u);
        CHECK(sink->m_entries[0].m_level == LogLevel::Error);

        // Even if it becomes readable.
        REQUIRE(std::filesystem::remove(files.m_desc.m_userFile));
        files.WriteUser(original);
        CHECK_FALSE(session.SaveUser());
    }
    CHECK(FileSystem::ReadText(files.m_desc.m_userFile) == original);
}

TEST_CASE("ConfigSession: SaveUser reports a file that cannot be written")
{
    const auto sink = std::make_shared<MemoryLogSink>();
    const ScopedLogSink scoped(sink);
    SessionFiles files;
    // The parent of the User file is a regular file, so it cannot be created.
    files.m_desc.m_userFile = files.m_desc.m_projectFile / "User.ini";
    CVarRegistry registry;
    ConfigSession session(registry, files.m_desc);
    sink->m_entries.clear();
    CHECK_FALSE(session.SaveUser());
    REQUIRE_FALSE(sink->m_entries.empty());
    CHECK(sink->m_entries.back().m_level == LogLevel::Error);
}

TEST_CASE("ConfigSession: missing Project and Scalability files are warnings, a missing User file is not")
{
    const auto sink = std::make_shared<MemoryLogSink>();
    const ScopedLogSink scoped(sink);
    SessionFiles files;
    REQUIRE(std::filesystem::remove(files.m_desc.m_projectFile));
    REQUIRE(std::filesystem::remove(files.m_desc.m_scalabilityFile));

    CVarRegistry registry;
    CVar<std::int32_t> size("t.Size", 1, "", CVarFlags::None, registry);
    size.Set(7, CVarLayer::Project);
    ConfigSession session(registry, files.m_desc);
    REQUIRE(sink->m_entries.size() == 2u);
    CHECK(sink->m_entries[0].m_level == LogLevel::Warning);
    CHECK(sink->m_entries[1].m_level == LogLevel::Warning);
    CHECK(size.Get() == 7);
    CHECK(session.SaveUser());
}

TEST_CASE("ConfigSession: empty paths are neither read nor written, without messages")
{
    const auto sink = std::make_shared<MemoryLogSink>();
    const ScopedLogSink scoped(sink);
    CVarRegistry registry;
    CVar<std::int32_t> size("t.Size", 1, "", CVarFlags::None, registry);
    size.Set(7, CVarLayer::Project);
    size.Set(8, CVarLayer::User);
    ConfigSession session(registry, ConfigSessionDesc{});
    CHECK(size.Get() == 8);
    CHECK(session.SaveUser());
    CHECK(sink->m_entries.empty());
}
