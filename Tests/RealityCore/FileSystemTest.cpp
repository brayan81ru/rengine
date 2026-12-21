#include "ScopedTempDirectory.h"

#include <RealityCore/Platform/FileSystem.h>
#include <RealityCore/Platform/Paths.h>

#include <doctest/doctest.h>

#include <array>
#include <cstddef>
#include <string>
#include <thread>
#include <vector>

using namespace reality::core;

namespace
{

std::size_t CountEntries(const std::filesystem::path& directory)
{
    std::size_t count = 0;
    for ([[maybe_unused]] const auto& entry : std::filesystem::directory_iterator(directory))
    {
        ++count;
    }
    return count;
}

} // namespace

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

TEST_CASE("FileSystem: a failed write keeps the previous file and leaves no temporary")
{
    const ScopedTempDirectory directory;
    const auto file = directory.GetPath() / "settings.ini";
    constexpr auto kWriteBits = std::filesystem::perms::owner_write | std::filesystem::perms::group_write |
                                std::filesystem::perms::others_write;
    REQUIRE(FileSystem::WriteText(file, "previous"));

    std::filesystem::permissions(file, kWriteBits, std::filesystem::perm_options::remove);
    CHECK_FALSE(FileSystem::WriteText(file, "new"));
    std::filesystem::permissions(file, std::filesystem::perms::owner_write, std::filesystem::perm_options::add);

    CHECK(FileSystem::ReadText(file) == std::string("previous"));
    CHECK(CountEntries(directory.GetPath()) == 1u);
}

TEST_CASE("FileSystem: replacing a file with shorter content, many times, leaves only the file")
{
    const ScopedTempDirectory directory;
    const auto file = directory.GetPath() / Paths::FromUtf8("ñandú 日本.ini").value();
    REQUIRE(FileSystem::WriteText(file, std::string(100000, 'a')));

    for (int index = 0; index < 20; ++index)
    {
        REQUIRE(FileSystem::WriteText(file, std::to_string(index)));
    }

    CHECK(FileSystem::ReadText(file) == std::string("19"));
    CHECK(CountEntries(directory.GetPath()) == 1u);
}

TEST_CASE("FileSystem: concurrent writers never produce a mixed file")
{
    constexpr int kThreads = 4;
    constexpr std::size_t kSize = 64 * 1024;
    const ScopedTempDirectory directory;
    const auto file = directory.GetPath() / "shared";

    // Individual writes may fail on Windows when two renames collide; the content must stay whole.
    std::vector<std::thread> writers;
    for (int thread = 0; thread < kThreads; ++thread)
    {
        writers.emplace_back([&file, thread] {
            const std::string content(kSize, static_cast<char>('a' + thread));
            for (int index = 0; index < 10; ++index)
            {
                static_cast<void>(FileSystem::WriteText(file, content));
            }
        });
    }
    for (std::thread& writer : writers)
    {
        writer.join();
    }

    const auto text = FileSystem::ReadText(file);
    REQUIRE(text.has_value());
    REQUIRE(text->size() == kSize);
    CHECK(*text == std::string(kSize, text->front()));
    CHECK(CountEntries(directory.GetPath()) == 1u);
}

TEST_CASE("FileSystem: directories are created with their parents")
{
    const ScopedTempDirectory directory;
    const auto nested = directory.GetPath() / "a" / Paths::FromUtf8("ñ b").value() / "c";

    CHECK(FileSystem::CreateDirectories(nested));
    CHECK(FileSystem::CreateDirectories(nested)); // Already there.
    CHECK(FileSystem::CreateDirectories(nested / ""));
    CHECK(FileSystem::WriteText(nested / "file", "x"));
    CHECK_FALSE(FileSystem::CreateDirectories(nested / "file"));
    CHECK_FALSE(FileSystem::CreateDirectories(nested / "file" / "child"));
    CHECK_FALSE(FileSystem::CreateDirectories({}));
}
