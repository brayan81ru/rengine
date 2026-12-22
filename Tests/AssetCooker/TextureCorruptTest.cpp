#include "CookFixture.h"
#include "TestImages.h"
#include "TextureModels.h"

#include <doctest/doctest.h>

#include <string>
#include <vector>

namespace
{

// Cooking the file must fail, naming it and saying why, and write nothing.
void CheckRejected(const std::string& name, const std::vector<std::byte>& file, const std::string& reason,
                   const reality::cooker::CookSettings& settings = {})
{
    CAPTURE(name);
    CookFixture fixture;
    fixture.Write(name, file);
    CHECK_FALSE(fixture.Cook(settings));
    CAPTURE(fixture.GetErrors());
    CHECK(fixture.GetErrors().find(name + ": ") != std::string::npos);
    CHECK(fixture.GetErrors().find(reason) != std::string::npos);
    CHECK(fixture.ReadOutput().empty());
}

std::vector<std::byte> Text(const std::string& text)
{
    const auto bytes = std::as_bytes(std::span(text.data(), text.size()));
    return {bytes.begin(), bytes.end()};
}

std::vector<std::byte> Cut(std::vector<std::byte> file, std::size_t removed)
{
    file.resize(file.size() - removed);
    return file;
}

} // namespace

TEST_CASE("Damaged images are errors")
{
    const auto pixels = TestImages::Gradient(16, 16);
    const std::vector<std::byte> png = TestImages::Png(pixels, 16, 16, 4);

    CheckRejected("empty.png", {}, "empty");
    CheckRejected("text.png", Text("not an image"), "not an image");
    CheckRejected("cut.png", Cut(png, 20), "truncated");
    std::vector<std::byte> flipped = png;
    flipped[flipped.size() / 2] ^= std::byte{1};
    CheckRejected("flipped.png", flipped, "CRC");

    const std::vector<std::uint8_t> blocks(12, 128);
    CheckRejected("cut.jpg", Cut(TestImages::Jpeg(blocks, 2, 2), 6), "truncated");

    CheckRejected("cut.tga", Cut(TestImages::Tga(pixels, 16, 16, 3, false), 5), "truncated");
    CheckRejected("runs.tga", Cut(TestImages::Tga(pixels, 16, 16, 3, true), 5), "truncated");
    CheckRejected("short.tga", Text("abc"), "truncated");

    for (const int compression : {1, 5, 8, 32773})
    {
        TiffOptions options;
        options.compression = static_cast<std::uint16_t>(compression);
        std::vector<std::byte> tiff = TestImages::Tiff(pixels, 16, 16, options);
        CheckRejected("cut.tif", Cut(tiff, 40), "TIFF");
    }
    std::vector<std::byte> tiff = TestImages::Tiff(pixels, 16, 16, {});
    tiff[4] = std::byte{0xFF};
    tiff[7] = std::byte{0xFF};
    CheckRejected("directory.tif", tiff, "outside the file");

    const std::vector<std::uint8_t> texels(16 * 16 * 4, 129);
    CheckRejected("cut.hdr", Cut(TestImages::Hdr(texels, 16, 16, false), 3), "truncated");
    CheckRejected("runs.hdr", Cut(TestImages::Hdr(texels, 16, 16, true), 3), "truncated");
    CheckRejected("header.hdr", Text("#?RADIANCE\nFORMAT=32-bit_rle_rgbe\n"), "header");

    const std::vector<float> linear(16 * 16 * 4, 0.5f);
    CheckRejected("cut.exr", Cut(TestImages::Exr(linear, 16, 16), 10), "EXR");
    CheckRejected("magic.exr", Text("\x76\x2F\x31\x01 junk"), "EXR");
}

TEST_CASE("Sizes that a header declares are checked before any memory is taken")
{
    reality::cooker::CookSettings settings;
    settings.texture.maxPixels = 64;
    const auto pixels = TestImages::Gradient(16, 16);
    CheckRejected("big.png", TestImages::Png(pixels, 16, 16, 4), "MaxMegapixels", settings);
    CheckRejected("big.tga", TestImages::Tga(pixels, 16, 16, 3, false), "MaxMegapixels", settings);
    CheckRejected("big.tif", TestImages::Tiff(pixels, 16, 16, {}), "MaxMegapixels", settings);
    CheckRejected("big.exr", TestImages::Exr(std::vector<float>(16 * 16 * 4, 1.0f), 16, 16), "MaxMegapixels", settings);
    CheckRejected("huge.hdr", Text("#?RADIANCE\nFORMAT=32-bit_rle_rgbe\n\n-Y 4000000000 +X 4000000000\n"),
                  "MaxMegapixels");
}

TEST_CASE("References to textures outside the source directory are errors")
{
    for (const char* uri : {"../secret.png", "%2E%2E/secret.png", "/etc/passwd.png", "C:/secret.png",
                            "file:///secret.png"})
    {
        CAPTURE(uri);
        CookFixture fixture;
        fixture.Write("A.glb", TextureModels::Glb("[{\"uri\":\"" + std::string(uri) + "\"}]", 1,
                                                  "\"pbrMetallicRoughness\":{\"baseColorTexture\":{\"index\":0}}"));
        CHECK_FALSE(fixture.Cook());
        CAPTURE(fixture.GetErrors());
        CHECK(fixture.GetErrors().find("outside the source directory") != std::string::npos);
    }
}

TEST_CASE("A texture reference that differs only in case is an error everywhere")
{
    CookFixture fixture;
    fixture.Write("Wood.png", TestImages::Png(TestImages::Gradient(4, 4), 4, 4, 4));
    fixture.Write("A.glb", TextureModels::Glb("[{\"uri\":\"wood.png\"}]", 1,
                                              "\"pbrMetallicRoughness\":{\"baseColorTexture\":{\"index\":0}}"));
    CHECK_FALSE(fixture.Cook());
    CHECK(fixture.GetErrors().find("differs only in case") != std::string::npos);
}

TEST_CASE("Two images that would give the same texture are an error")
{
    CookFixture fixture;
    const std::vector<std::byte> png = TestImages::Png(TestImages::Gradient(4, 4), 4, 4, 4);
    fixture.Write("Wood.png", png);
    fixture.Write("Wood.jpeg", png);
    CHECK_FALSE(fixture.Cook());
    CHECK(fixture.GetErrors().find("Wood.dds") != std::string::npos);
}

TEST_CASE("Invalid glTF image and texture references are errors")
{
    const std::string material = "\"pbrMetallicRoughness\":{\"baseColorTexture\":{\"index\":0}}";
    const std::vector<std::byte> models[] = {
        TextureModels::Glb("[{\"bufferView\":99,\"mimeType\":\"image/png\"}]", 1, material),
        TextureModels::Glb("[{}]", 1, material),
        TextureModels::Glb("[]", 1, material),
        TextureModels::Glb("[{\"uri\":\"a.png\"}]", 1, "\"normalTexture\":{\"index\":7}"),
        TextureModels::Glb("[{\"uri\":\"a.png\"}]", 1,
                           "\"extensions\":{\"X\":{\"clearcoatTexture\":{\"index\":7}}}"),
    };
    for (const std::vector<std::byte>& model : models)
    {
        CookFixture fixture;
        fixture.Write("A.glb", model);
        CHECK_FALSE(fixture.Cook());
        CHECK(fixture.GetErrors().find("A.glb: ") != std::string::npos);
    }
}

TEST_CASE("A damaged embedded texture is an error")
{
    CookFixture fixture;
    fixture.Write("A.glb", TextureModels::Glb("[{\"bufferView\":3,\"mimeType\":\"image/png\",\"name\":\"Bad\"}]", 1,
                                              "\"pbrMetallicRoughness\":{\"baseColorTexture\":{\"index\":0}}",
                                              Text("garbage")));
    CHECK_FALSE(fixture.Cook());
    CHECK(fixture.GetErrors().find("A/Bad: ") != std::string::npos);
    CHECK(fixture.ReadOutput().empty());
}

TEST_CASE("An unknown format name is an error that lists the accepted ones")
{
    reality::cooker::CookSettings settings;
    settings.texture.normalFormat = "bc1";
    CookFixture fixture;
    fixture.Write("A.png", TestImages::Png(TestImages::Gradient(4, 4), 4, 4, 4));
    CHECK_FALSE(fixture.Cook(settings));
    CHECK(fixture.GetErrors().find("sys.Cooker.Texture.NormalFormat") != std::string::npos);
    CHECK(fixture.GetErrors().find("bc5") != std::string::npos);
}
