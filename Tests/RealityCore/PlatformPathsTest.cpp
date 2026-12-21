#include <RealityCore/Platform/PlatformDebug.h>
#include <RealityCore/Platform/PlatformPaths.h>

#include <doctest/doctest.h>

#include <filesystem>

using namespace reality::core;

TEST_CASE("PlatformPaths: executable path points to this test binary")
{
    const auto path = PlatformPaths::ExecutablePath();
    REQUIRE(path.has_value());
    CHECK(path->is_absolute());
    CHECK(std::filesystem::is_regular_file(*path));
    CHECK(path->stem() == "RealityCoreTests");
}

TEST_CASE("PlatformPaths: user data directory is an absolute path")
{
    const auto path = PlatformPaths::UserDataDirectory();
    REQUIRE(path.has_value());
    CHECK(path->is_absolute());
}

TEST_CASE("PlatformDebug: the debugger query is callable")
{
    // The value depends on how the tests are run.
    static_cast<void>(PlatformDebug::IsDebuggerAttached());
}
