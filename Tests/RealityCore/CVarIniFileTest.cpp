#include "MemoryLogSink.h"
#include "ScopedLogSink.h"
#include "ScopedTempDirectory.h"

#include <RealityCore/CVar/CVar.h>
#include <RealityCore/Config/CVarIniFile.h>
#include <RealityCore/Platform/FileSystem.h>

#include <doctest/doctest.h>

#include <cstdint>
#include <memory>
#include <string>

using namespace reality::core;

TEST_CASE("CVarIniFile: a load followed by a save does not change a single byte")
{
    const ScopedTempDirectory directory;
    const auto path = directory.GetPath() / "Engine.ini";
    const std::string text = "\xEF\xBB\xBF; project\r\n[Other]\r\nx = 1\r\n\r\n[CVars]\r\n"
                             "t.Bool   = 1\r\nt.Float = 1.50\r\nt.String = \"a b\"\r\n"
                             "; note\r\nt.Later = keep me\r\nnot a line\r\n";
    REQUIRE(FileSystem::WriteText(path, text));

    CVarRegistry registry;
    CVar<bool> flag("t.Bool", false, "", CVarFlags::None, registry);
    CVar<float> scale("t.Float", 0.0f, "", CVarFlags::None, registry);
    CVar<std::string> name("t.String", "", "", CVarFlags::None, registry);
    CHECK(CVarIniFile::Load(path, CVarLayer::User, registry) == ConfigLoadResult::Loaded);
    CHECK(flag.Get());
    CHECK(scale.Get() == 1.5f);
    CHECK(name.Get() == "a b");

    CHECK(CVarIniFile::Save(path, CVarLayer::User, registry));
    CHECK(FileSystem::ReadText(path) == text);
}

TEST_CASE("CVarIniFile: values of every type round-trip through a new file")
{
    const ScopedTempDirectory directory;
    const auto path = directory.GetPath() / "new" / "folder" / "User.ini";

    CVarRegistry source;
    CVar<bool> flag("t.Bool", false, "", CVarFlags::None, source);
    CVar<std::int32_t> count("t.Int", 0, "", CVarFlags::None, source);
    CVar<float> scale("t.Float", 0.0f, "", CVarFlags::None, source);
    CVar<std::string> name("t.String", "", "", CVarFlags::None, source);
    CVar<std::int32_t> untouched("t.Untouched", 5, "", CVarFlags::None, source);
    flag.Set(true, CVarLayer::User);
    count.Set(-2147483647 - 1, CVarLayer::User);
    scale.Set(0.1f, CVarLayer::User);
    name.Set("  \"two\"\nlines\\ ", CVarLayer::User);
    untouched.Set(9, CVarLayer::Runtime); // Another layer: not saved.
    REQUIRE(CVarIniFile::Save(path, CVarLayer::User, source));

    CVarRegistry target;
    REQUIRE(CVarIniFile::Load(path, CVarLayer::User, target) == ConfigLoadResult::Loaded);
    // Registered after the load: the values were waiting.
    CVar<bool> flag2("t.Bool", false, "", CVarFlags::None, target);
    CVar<std::int32_t> count2("t.Int", 0, "", CVarFlags::None, target);
    CVar<float> scale2("t.Float", 0.0f, "", CVarFlags::None, target);
    CVar<std::string> name2("t.String", "", "", CVarFlags::None, target);
    CVar<std::int32_t> untouched2("t.Untouched", 5, "", CVarFlags::None, target);
    CHECK(flag2.Get());
    CHECK(count2.Get() == count.Get());
    CHECK(scale2.Get() == 0.1f);
    CHECK(name2.Get() == name.Get());
    CHECK(untouched2.Get() == 5);
}

TEST_CASE("CVarIniFile: saving makes the section match the layer and preserves the rest")
{
    const ScopedTempDirectory directory;
    const auto path = directory.GetPath() / "User.ini";
    REQUIRE(FileSystem::WriteText(path, "; mine\n[CVars]\nt.A = 1\nt.B = 2\n\n[Other]\nt.B = 3\n"));

    CVarRegistry registry;
    CVar<std::int32_t> a("t.A", 0, "", CVarFlags::None, registry);
    CVar<std::int32_t> b("t.B", 0, "", CVarFlags::None, registry);
    CVar<std::int32_t> c("t.C", 0, "", CVarFlags::None, registry);
    REQUIRE(CVarIniFile::Load(path, CVarLayer::User, registry) == ConfigLoadResult::Loaded);
    a.Set(10, CVarLayer::User);
    c.Set(30, CVarLayer::User);
    registry.Clear("t.B", CVarLayer::User);
    REQUIRE(CVarIniFile::Save(path, CVarLayer::User, registry));
    CHECK(FileSystem::ReadText(path) == "; mine\n[CVars]\nt.A = 10\nt.C = 30\n\n[Other]\nt.B = 3\n");
}

TEST_CASE("CVarIniFile: saving keeps, byte for byte, the entries that Load does not apply")
{
    const auto sink = std::make_shared<MemoryLogSink>();
    const ScopedLogSink scoped(sink);
    const ScopedTempDirectory directory;
    const auto path = directory.GetPath() / "User.ini";
    const std::string kept = "[CVars]\r\nt.Int   =  abc\r\nbad name = \"1\"\r\nt..Dots=2\r\nt.Unknown = 3 \r\n";
    REQUIRE(FileSystem::WriteText(path, kept + "t.Valid = 4\r\n"));

    CVarRegistry registry;
    CVar<std::int32_t> number("t.Int", 0, "", CVarFlags::None, registry);
    CVar<std::int32_t> valid("t.Valid", 0, "", CVarFlags::None, registry);
    CVar<std::int32_t> added("t.Added", 0, "", CVarFlags::None, registry);
    SUBCASE("after loading them")
    {
        REQUIRE(CVarIniFile::Load(path, CVarLayer::User, registry) == ConfigLoadResult::Loaded);
        CHECK(valid.Get() == 4);
    }
    SUBCASE("without loading them")
    {
    }

    // The valid value is cleared, and so removed. Adding another one forces a rewrite.
    registry.Clear("t.Valid", CVarLayer::User);
    added.Set(5, CVarLayer::User);
    REQUIRE(CVarIniFile::Save(path, CVarLayer::User, registry));
    CHECK(FileSystem::ReadText(path) == kept + "t.Added = 5\r\n");
}

// DevelopmentOnly forbids layers only in Shipping, where there are no unit tests; StartupOnly
// forbids the Runtime layer in every build and goes through the same rule.
TEST_CASE("CVarIniFile: saving keeps the entries of a layer that the flags forbid")
{
    const auto sink = std::make_shared<MemoryLogSink>();
    const ScopedLogSink scoped(sink);
    const ScopedTempDirectory directory;
    const auto path = directory.GetPath() / "Runtime.ini";
    const std::string text = "[CVars]\nt.Startup  = 2\n";
    REQUIRE(FileSystem::WriteText(path, text));

    CVarRegistry registry;
    CVar<std::int32_t> startup("t.Startup", 1, "", CVarFlags::StartupOnly, registry);
    REQUIRE(CVarIniFile::Load(path, CVarLayer::Runtime, registry) == ConfigLoadResult::Loaded);
    CHECK(startup.Get() == 1);
    CHECK(sink->m_entries.size() == 1u);
    REQUIRE(CVarIniFile::Save(path, CVarLayer::Runtime, registry));
    CHECK(FileSystem::ReadText(path) == text);
}

TEST_CASE("CVarIniFile: missing, unreadable and oversized files leave everything as it was")
{
    const ScopedTempDirectory directory;
    CVarRegistry registry;
    CVar<std::int32_t> cvar("t.A", 0, "", CVarFlags::None, registry);
    cvar.Set(7, CVarLayer::User);

    CHECK(CVarIniFile::Load(directory.GetPath() / "none.ini", CVarLayer::User, registry) ==
          ConfigLoadResult::NotFound);
    CHECK(CVarIniFile::Load(directory.GetPath(), CVarLayer::User, registry) == ConfigLoadResult::Unreadable);
    CHECK_FALSE(CVarIniFile::Save(directory.GetPath(), CVarLayer::User, registry));

    const auto path = directory.GetPath() / "big.ini";
    const std::string big = "[CVars]\nt.A = 1\n" + std::string(1024 * 1024, ';');
    REQUIRE(FileSystem::WriteText(path, big));
    CHECK(CVarIniFile::Load(path, CVarLayer::User, registry) == ConfigLoadResult::Unreadable);
    CHECK_FALSE(CVarIniFile::Save(path, CVarLayer::User, registry));
    CHECK(FileSystem::ReadText(path) == big);
    CHECK(cvar.Get() == 7);
}

TEST_CASE("CVarIniFile: hostile contents are logged and skipped")
{
    const ScopedTempDirectory directory;
    const auto path = directory.GetPath() / "bad.ini";
    REQUIRE(FileSystem::WriteText(path, "[CVars]\nt.A = 99999999999999999999\nbad name = 1\ngarbage\n"));

    const auto sink = std::make_shared<MemoryLogSink>();
    const ScopedLogSink scoped(sink);
    CVarRegistry registry;
    CVar<std::int32_t> cvar("t.A", 3, "", CVarFlags::None, registry);
    CHECK(CVarIniFile::Load(path, CVarLayer::Project, registry) == ConfigLoadResult::Loaded);
    CHECK(cvar.Get() == 3);
    CHECK(registry.GetLayer(CVarLayer::Project).empty());
    CHECK(sink->m_entries.size() == 3u);
}
