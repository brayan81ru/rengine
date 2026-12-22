#include "../RealityCore/ScopedTempDirectory.h"
#include "Development/HlslFileScanner.h"

#include <RealityCore/Platform/FileSystem.h>
#include <RealityCore/Platform/Paths.h>

#include <doctest/doctest.h>

#include <chrono>
#include <filesystem>
#include <string>
#include <vector>

using namespace reality;
using namespace reality::rendercore;

namespace
{

using Paths = std::vector<std::string>;

} // namespace

TEST_CASE("HlslFileScanner: new and changed shader files, by relative path and sorted")
{
    const ScopedTempDirectory temp;
    const std::filesystem::path root = temp.GetPath();
    const std::filesystem::path sub = root / core::Paths::FromUtf8("Sub ñ").value();
    REQUIRE(core::FileSystem::WriteText(root / "Old.hlsl", "1"));
    REQUIRE(std::filesystem::create_directory(sub));
    HlslFileScanner scanner(root);
    CHECK(scanner.Scan().empty());

    REQUIRE(core::FileSystem::WriteText(root / "Old.hlsl", "22"));
    REQUIRE(core::FileSystem::WriteText(sub / "New.hlsli", "1"));
    REQUIRE(core::FileSystem::WriteText(root / "Notes.txt", "1"));
    REQUIRE(core::FileSystem::WriteText(root / "Old.hlsl.bak", "1"));
    CHECK(scanner.Scan() == Paths{"Old.hlsl", "Sub ñ/New.hlsli"});
    CHECK(scanner.Scan().empty());

    // The same size, another time.
    std::filesystem::last_write_time(root / "Old.hlsl",
                                     std::filesystem::last_write_time(root / "Old.hlsl") + std::chrono::seconds(2));
    CHECK(scanner.Scan() == Paths{"Old.hlsl"});
}

TEST_CASE("HlslFileScanner: a deleted file does not count, and counts as new if it comes back")
{
    const ScopedTempDirectory temp;
    const std::filesystem::path file = temp.GetPath() / "A.hlsl";
    REQUIRE(core::FileSystem::WriteText(file, "1"));
    const auto time = std::filesystem::last_write_time(file);
    HlslFileScanner scanner(temp.GetPath());

    REQUIRE(std::filesystem::remove(file));
    CHECK(scanner.Scan().empty());
    REQUIRE(core::FileSystem::WriteText(file, "1"));
    std::filesystem::last_write_time(file, time);
    CHECK(scanner.Scan() == Paths{"A.hlsl"});
}

TEST_CASE("HlslFileScanner: a folder that does not exist has no files")
{
    const ScopedTempDirectory temp;
    HlslFileScanner scanner(temp.GetPath() / "missing");
    CHECK(scanner.Scan().empty());
}
