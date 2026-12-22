#include "CookFixture.h"
#include "TestModels.h"

#include <RealityCore/Hash/Fnv1a64.h>
#include <RealityCore/Platform/FileSystem.h>

#include <doctest/doctest.h>

#include <cstdint>
#include <format>
#include <map>
#include <string>

using reality::core::Fnv1a64;

namespace
{

void AddModels(const CookFixture& fixture)
{
    for (const char* name : {"Cube.obj", "Cube.mtl"})
    {
        const auto data =
            reality::core::FileSystem::ReadBinary(std::filesystem::path(REALITY_COOKER_TEST_DATA) / name);
        REQUIRE(data);
        fixture.Write(std::string("Props/") + name, *data);
    }
    fixture.Write("Grid.glb", TestModels::Grid());
    fixture.Write("Props/Quad.glb", TestModels::Quad("\"scale\":[-1,1,1],\"rotation\":[0.5,0.5,0.5,0.5]"));
}

} // namespace

TEST_CASE("Cooking the same content twice gives the same bytes")
{
    CookFixture first;
    CookFixture second;
    AddModels(first);
    AddModels(second);
    REQUIRE(first.Cook());
    REQUIRE(second.Cook());
    CHECK(first.ReadOutput() == second.ReadOutput());

    const auto before = first.ReadOutput();
    REQUIRE(first.Cook()); // Over its own output.
    CHECK(first.ReadOutput() == before);
}

// The same hashes on Windows, Linux x64 and macOS ARM64: the output does not depend on the platform.
// A change of the cooker, of its dependencies or of a format that changes the bytes must update them.
TEST_CASE("The cooked bytes are those of every platform")
{
    CookFixture fixture;
    AddModels(fixture);
    REQUIRE(fixture.Cook());

    const std::map<std::string, std::uint64_t> expected = {
        {"Assets.rmanifest", 0xD18517C7F55E912Eull},
        {"Grid.rmesh", 0xA71189B181018DB9ull},
        {"Grid/Mo_ss.rmat", 0xA287B59C0ADBD61Full},
        {"Grid/Stone.rmat", 0xC631F55A5A930D91ull},
        {"Props/Cube.rmesh", 0x9AA1094245798BBEull},
        {"Props/Cube/Glass.rmat", 0xA9AD8C9E4A7223B9ull},
        {"Props/Cube/Red.rmat", 0x926A2D8897F7E0D5ull},
        {"Props/Quad.rmesh", 0x246C50461C7BD78Aull},
    };
    std::map<std::string, std::uint64_t> actual;
    for (const auto& [path, bytes] : fixture.ReadOutput())
    {
        actual[path] = Fnv1a64::Hash(std::span<const std::byte>(bytes));
    }
    for (const auto& [path, hash] : actual)
    {
        MESSAGE(std::format("{{\"{}\", 0x{:016X}ull}},", path, hash));
    }
    CHECK(actual == expected);
}
