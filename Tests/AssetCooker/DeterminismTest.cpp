#include "CookFixture.h"
#include "TestImages.h"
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
    fixture.Write("Sphere.glb", TestModels::Sphere(24));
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
        {"Assets.rmanifest", 0x6F45D8AE3A2411DEull},
        {"Grid.rmesh", 0xD089FFAA54B30CA2ull},
        {"Grid/Mo_ss.rmat", 0xA287B59C0ADBD61Full},
        {"Grid/Stone.rmat", 0xC631F55A5A930D91ull},
        {"Pipelines.rpipelines", 0x8C48EB954AAF95E2ull},
        {"Props/Cube.rmesh", 0x9AA1094245798BBEull},
        {"Props/Cube/Glass.rmat", 0xA9AD8C9E4A7223B9ull},
        {"Props/Cube/Red.rmat", 0x926A2D8897F7E0D5ull},
        {"Props/Quad.rmesh", 0x246C50461C7BD78Aull},
        {"Sphere.rmesh", 0xA1D1A86531D68761ull},
        {"Sphere/One.rmat", 0xB875D0F2AE30710Cull},
        {"Sphere/Two.rmat", 0xB875D0F2AE30710Cull},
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

namespace
{

// One image of every source format, and every compressor.
std::map<std::string, std::uint64_t> CookTextures(std::uint32_t workers, const char* colorFormat)
{
    const auto color = TestImages::Gradient(37, 21, true);
    TiffOptions tiff;
    tiff.compression = 5;
    tiff.bits = 16;
    std::vector<std::uint8_t> gray;
    std::vector<std::uint8_t> rgbe;
    std::vector<float> linear;
    for (int i = 0; i < 24 * 12; ++i)
    {
        gray.push_back(static_cast<std::uint8_t>(i * 7 % 251));
        rgbe.insert(rgbe.end(), {static_cast<std::uint8_t>(i % 256), static_cast<std::uint8_t>(i * 3 % 256), 99,
                                 static_cast<std::uint8_t>(126 + i % 6)});
        linear.insert(linear.end(), {static_cast<float>(i) / 16.0f, static_cast<float>(i % 13) / 8.0f, 0.75f, 1.0f});
    }
    CookFixture fixture;
    fixture.Write("Png.png", TestImages::Png(color, 37, 21, 4));
    fixture.Write("Gray.png", TestImages::Png(gray, 24, 12, 1));
    fixture.Write("Jpeg.jpg", TestImages::Jpeg({10, 200, 60, 250, 30, 90, 128, 128, 200, 77, 140, 110}, 2, 2));
    fixture.Write("Tga.tga", TestImages::Tga(color, 37, 21, 3, true));
    fixture.Write("Tiff.tif", TestImages::Tiff(color, 37, 21, tiff));
    fixture.Write("Hdr.hdr", TestImages::Hdr(rgbe, 24, 12, true));
    fixture.Write("Exr.exr", TestImages::Exr(linear, 24, 12));
    reality::cooker::CookSettings settings;
    settings.texture.workerCount = workers;
    settings.texture.colorFormat = colorFormat;
    const bool cooked = fixture.Cook(settings);
    INFO(fixture.GetErrors());
    REQUIRE(cooked);
    std::map<std::string, std::uint64_t> hashes;
    for (const auto& [path, bytes] : fixture.ReadOutput())
    {
        hashes[path] = Fnv1a64::Hash(std::span<const std::byte>(bytes));
    }
    return hashes;
}

} // namespace

TEST_CASE("The threads do not change the cooked textures")
{
    CHECK(CookTextures(1, "auto") == CookTextures(7, "auto"));
}

// As the models above: the same bytes on Windows x64, Linux x64 and macOS ARM64.
TEST_CASE("The cooked textures are those of every platform")
{
    const std::map<std::string, std::uint64_t> expected = {
        {"auto/Assets.rmanifest", 0xA92F5825F82A0E87ull},
        {"auto/Exr.dds", 0x501DF0DFE2DD917Eull},
        {"auto/Gray.dds", 0xEA1DCB2206A9771Aull},
        {"auto/Hdr.dds", 0xA2305F4CB7C32DD0ull},
        {"auto/Jpeg.dds", 0xFBD25398FECDBE39ull},
        {"auto/Png.dds", 0x6EF11488CCB85AA9ull},
        {"auto/Tga.dds", 0x38B5232EFC4F94D4ull},
        {"auto/Tiff.dds", 0x38B5232EFC4F94D4ull},
        {"bc1/Assets.rmanifest", 0x3736225015372EF6ull},
        {"bc1/Exr.dds", 0x501DF0DFE2DD917Eull},
        {"bc1/Gray.dds", 0xEA1DCB2206A9771Aull},
        {"bc1/Hdr.dds", 0xA2305F4CB7C32DD0ull},
        {"bc1/Jpeg.dds", 0x58751AE92D3FF59Eull},
        {"bc1/Png.dds", 0x665BC7F08A3A6125ull},
        {"bc1/Tga.dds", 0xDDA28C24F886C334ull},
        {"bc1/Tiff.dds", 0xDDA28C24F886C334ull},
        {"bc3/Assets.rmanifest", 0x3CEB84B25FBBC13Eull},
        {"bc3/Exr.dds", 0x501DF0DFE2DD917Eull},
        {"bc3/Gray.dds", 0xEA1DCB2206A9771Aull},
        {"bc3/Hdr.dds", 0xA2305F4CB7C32DD0ull},
        {"bc3/Jpeg.dds", 0x92985E6B187BC69Dull},
        {"bc3/Png.dds", 0x070BD47CF3E35E8Dull},
        {"bc3/Tga.dds", 0xD35D6FD91A23EC90ull},
        {"bc3/Tiff.dds", 0xD35D6FD91A23EC90ull},
    };
    std::map<std::string, std::uint64_t> actual;
    for (const char* format : {"auto", "bc1", "bc3"})
    {
        for (const auto& [path, hash] : CookTextures(0, format))
        {
            actual[std::string(format) + "/" + path] = hash;
        }
    }
    for (const auto& [path, hash] : actual)
    {
        MESSAGE(std::format("{{\"{}\", 0x{:016X}ull}},", path, hash));
    }
    CHECK(actual == expected);
}

// Materials written by hand, a chain of instances among them.
TEST_CASE("The cooked materials written by hand are those of every platform")
{
    CookFixture fixture;
    fixture.Write("Wood.png", TestImages::Png(TestImages::Gradient(8, 8), 8, 8, 4));
    fixture.Write("Master.rmaterial", std::string_view(R"({
        "shader": "Core_PBR", "blendMode": "masked", "alphaCutoff": 0.3, "twoSided": true,
        "parameters": { "RoughnessFactor": 0.1, "BaseColorFactor": [0.2, 0.3, 0.7, 1], "EmissiveFactor": [1e-3, 0, 5e4] },
        "textures": { "NormalTexture": "Wood.dds", "BaseColorTexture": "Wood.dds" }
    })"));
    fixture.Write("Child.rmatinst", std::string_view(R"({
        "parent": "Master.rmat", "parameters": { "MetallicFactor": 0.9 }, "textures": { "EmissiveTexture": "Wood.dds" }
    })"));
    fixture.Write("GrandChild.rmatinst",
                  std::string_view(R"({ "parent": "Child.rmat", "parameters": { "NormalScale": 2 } })"));
    REQUIRE_MESSAGE(fixture.Cook(), fixture.GetErrors());

    const std::map<std::string, std::uint64_t> expected = {
        {"Child.rmat", 0x6546EADD6601295Dull},
        {"GrandChild.rmat", 0x007F76FDEAFEF0F0ull},
        {"Master.rmat", 0x8FF8A8078924F267ull},
    };
    std::map<std::string, std::uint64_t> actual;
    for (const auto& [path, bytes] : fixture.ReadOutput())
    {
        if (path.ends_with(".rmat"))
        {
            actual[path] = Fnv1a64::Hash(std::span<const std::byte>(bytes));
        }
    }
    for (const auto& [path, hash] : actual)
    {
        MESSAGE(std::format("{{\"{}\", 0x{:016X}ull}},", path, hash));
    }
    CHECK(actual == expected);
}
