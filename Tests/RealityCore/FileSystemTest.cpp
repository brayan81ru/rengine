#include "ScopedTempDirectory.h"

#include <RealityCore/Platform/FileSystem.h>
#include <RealityCore/Platform/Paths.h>

#include <doctest/doctest.h>

#include <array>
#include <cstddef>
#include <string>

using namespace reality::core;

TEST_CASE("FileSystem: binary and text round trip on non ASCII paths")
{
    const ScopedTempDirectory directory;
    const auto file = directory.GetPath() / Paths::FromUtf8("datos ñ.bin").value();
    const std::array<std::byte, 5> data{std::byte{0}, std::byte{13}, std::byte{10}, std::byte{26}, std::byte{255}};

    REQUIRE(FileSystem::WriteBinary(file, data));
    const auto bytes = FileSystem::ReadBinary(file);
    REQUIRE(bytes.has_value());
    CHECK(*bytes == std::vector<std::byte>(data.begin(), data.end()));

    REQUIRE(FileSystem::WriteText(file, "línea 1\nline 2\n"));
    CHECK(FileSystem::ReadText(file) == std::string("línea 1\nline 2\n"));
}

TEST_CASE("FileSystem: empty files, missing files and directories")
{
    const ScopedTempDirectory directory;
    const auto empty = directory.GetPath() / "empty";

    REQUIRE(FileSystem::WriteText(empty, ""));
    CHECK(FileSystem::ReadText(empty) == std::string());
    CHECK_FALSE(FileSystem::ReadText(directory.GetPath() / "missing").has_value());
    CHECK_FALSE(FileSystem::ReadBinary(directory.GetPath()).has_value());
    CHECK_FALSE(FileSystem::WriteText(directory.GetPath() / "missing" / "file", "x"));
    CHECK_FALSE(FileSystem::WriteText(directory.GetPath(), "x"));
}
