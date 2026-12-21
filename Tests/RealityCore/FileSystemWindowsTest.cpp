// Windows only (see CMakeLists.txt): an open std::ifstream blocks the rename, which makes a
// write fail after the temporary file is complete.
#include "ScopedTempDirectory.h"

#include <RealityCore/Platform/FileSystem.h>

#include <doctest/doctest.h>

#include <fstream>
#include <iterator>
#include <string>

using namespace reality::core;

TEST_CASE("FileSystem: a blocked rename keeps the previous file and removes the temporary")
{
    const ScopedTempDirectory directory;
    const auto file = directory.GetPath() / "locked";
    REQUIRE(FileSystem::WriteText(file, "previous"));
    {
        const std::ifstream reader(file);
        REQUIRE(reader.is_open());
        CHECK_FALSE(FileSystem::WriteText(file, "new"));
    }

    CHECK(FileSystem::ReadText(file) == std::string("previous"));
    CHECK(std::distance(std::filesystem::directory_iterator(directory.GetPath()),
                        std::filesystem::directory_iterator()) == 1);
    CHECK(FileSystem::WriteText(file, "new"));
}
