#include "CookFixture.h"
#include "DdsFile.h"
#include "TestImages.h"

#include <RealityCore/Formats/DdsHeaderDxt10.h>

#include <doctest/doctest.h>

#include <algorithm>
#include <cstdlib>
#include <string>

using reality::core::DdsHeaderDxt10;
using reality::core::DxgiFormat;

namespace
{

// Cooks one image and returns its .dds, already checked.
DdsFile CookImage(const std::string& name, const std::vector<std::byte>& file,
                  const reality::cooker::CookSettings& settings = {})
{
    CookFixture fixture;
    fixture.Write(name, file);
    const bool cooked = fixture.Cook(settings);
    INFO(fixture.GetErrors());
    REQUIRE(cooked);
    const auto output = fixture.ReadOutput();
    const std::string path = name.substr(0, name.find_last_of('.')) + ".dds";
    REQUIRE(output.contains(path));
    DdsFile dds(output.at(path));
    REQUIRE(dds.GetError() == "");
    return dds;
}

// Largest difference, over the first channels, between a mip and the pixels it was made from.
int Difference(const std::vector<std::int32_t>& texels, const std::vector<std::uint8_t>& pixels, int channels)
{
    REQUIRE(texels.size() == pixels.size());
    int largest = 0;
    for (std::size_t i = 0; i < texels.size(); ++i)
    {
        if (static_cast<int>(i % 4) < channels)
        {
            largest = std::max(largest, std::abs(texels[i] - static_cast<int>(pixels[i])));
        }
    }
    return largest;
}

void CheckColor(const DdsFile& dds, const std::vector<std::uint8_t>& pixels, int channels = 4)
{
    CHECK(dds.GetFormat() == DxgiFormat::Bc7UnormSrgb);
    CHECK(dds.GetWidth() == 32);
    CHECK(dds.GetHeight() == 16);
    CHECK(dds.GetMipCount() == 6);
    CHECK(Difference(dds.Decode(), pixels, channels) <= 6);
}

constexpr int kWidth = 32;
constexpr int kHeight = 16;

} // namespace

TEST_CASE("A PNG cooks into a BC7 sRGB texture with all its mips")
{
    const auto pixels = TestImages::Gradient(kWidth, kHeight);
    const DdsFile dds = CookImage("Wood.png", TestImages::Png(pixels, kWidth, kHeight, 4));
    CheckColor(dds, pixels);
    CHECK(dds.GetAlphaMode() == DdsHeaderDxt10::kAlphaModeOpaque);
}

TEST_CASE("A transparent PNG keeps its alpha")
{
    const auto pixels = TestImages::Gradient(kWidth, kHeight, true);
    const DdsFile dds = CookImage("Glass.PNG", TestImages::Png(pixels, kWidth, kHeight, 4));
    CheckColor(dds, pixels);
    CHECK(dds.GetAlphaMode() == DdsHeaderDxt10::kAlphaModeStraight);
}

TEST_CASE("A gray image that no material uses is linear BC4")
{
    std::vector<std::uint8_t> gray;
    for (int i = 0; i < 64; ++i)
    {
        gray.push_back(static_cast<std::uint8_t>(i + 90));
    }
    const DdsFile dds = CookImage("Mask.png", TestImages::Png(gray, 8, 8, 1));
    CHECK(dds.GetFormat() == DxgiFormat::Bc4Unorm);
    const auto texels = dds.Decode();
    for (std::size_t i = 0; i < gray.size(); ++i)
    {
        CHECK(std::abs(texels[i * 4] - gray[i]) <= 3);
    }
}

TEST_CASE("A JPEG cooks into a texture")
{
    // Gray blocks: Y is the value and both chroma are 128.
    const std::vector<std::uint8_t> blocks = {40, 128, 128, 90, 128, 128, 160, 128, 128, 220, 128, 128};
    const DdsFile dds = CookImage("Photo.jpg", TestImages::Jpeg(blocks, 2, 2));
    CHECK(dds.GetFormat() == DxgiFormat::Bc7UnormSrgb);
    CHECK(dds.GetWidth() == 16);
    CHECK(dds.GetHeight() == 16);
    CHECK(dds.GetMipCount() == 5);
    const auto texels = dds.Decode();
    const auto at = [&texels](int x, int y) { return texels[static_cast<std::size_t>(y * 16 + x) * 4]; };
    CHECK(std::abs(at(3, 3) - 40) <= 1);
    CHECK(std::abs(at(12, 3) - 90) <= 1);
    CHECK(std::abs(at(3, 12) - 160) <= 1);
    CHECK(std::abs(at(12, 12) - 220) <= 1);
}

TEST_CASE("A TGA cooks into a texture, plain or run length encoded")
{
    const auto pixels = TestImages::Gradient(kWidth, kHeight, true);
    const DdsFile plain = CookImage("A.tga", TestImages::Tga(pixels, kWidth, kHeight, 4, false));
    const DdsFile encoded = CookImage("A.tga", TestImages::Tga(pixels, kWidth, kHeight, 4, true));
    CheckColor(plain, pixels);
    CHECK(plain.Decode() == encoded.Decode());
    CheckColor(CookImage("B.tga", TestImages::Tga(pixels, kWidth, kHeight, 3, false)), pixels, 3);
}

TEST_CASE("A TIFF cooks into a texture whatever its layout and compression")
{
    const auto pixels = TestImages::Gradient(kWidth, kHeight, true);
    const std::vector<std::uint8_t> opaque = TestImages::Gradient(kWidth, kHeight);
    const TiffOptions cases[] = {
        {1, 3, 8, false, false, 0},  {5, 3, 8, false, false, 0},  {5, 3, 8, false, true, 0},
        {8, 3, 8, false, true, 0},   {32773, 3, 8, false, false, 0}, {1, 3, 16, true, false, 0},
        {8, 3, 16, false, true, 0},  {5, 3, 8, true, false, 16},  {1, 4, 8, false, false, 16},
    };
    for (const TiffOptions& options : cases)
    {
        CAPTURE(options.compression);
        CAPTURE(options.bits);
        CAPTURE(options.tileSize);
        CAPTURE(options.predictor);
        const DdsFile dds = CookImage("A.tif", TestImages::Tiff(pixels, kWidth, kHeight, options));
        CheckColor(dds, options.channels == 4 ? pixels : opaque, options.channels);
    }
}

TEST_CASE("A large LZW TIFF exercises every code width")
{
    const auto pixels = TestImages::Gradient(96, 64);
    TiffOptions options;
    options.compression = 5;
    options.tileSize = 64; // More than 4096 bytes per tile.
    const DdsFile dds = CookImage("Big.tiff", TestImages::Tiff(pixels, 96, 64, options));
    CHECK(Difference(dds.Decode(), pixels, 3) <= 8);
}

TEST_CASE("A floating point TIFF is HDR")
{
    const auto pixels = TestImages::Gradient(8, 8);
    TiffOptions options;
    options.bits = 32;
    CHECK(CookImage("F.tif", TestImages::Tiff(pixels, 8, 8, options)).GetFormat() == DxgiFormat::Bc6hUf16);
}

TEST_CASE("A Radiance HDR cooks into BC6H")
{
    // Exponent 130: values are mantissa / 64. Two flat halves.
    std::vector<std::uint8_t> texels;
    for (int y = 0; y < 8; ++y)
    {
        for (int x = 0; x < 16; ++x)
        {
            const std::uint8_t level = x < 8 ? 64 : 192;
            texels.insert(texels.end(), {level, static_cast<std::uint8_t>(level / 2), 32, 130});
        }
    }
    for (const bool runLength : {false, true})
    {
        const DdsFile dds = CookImage("Sky.hdr", TestImages::Hdr(texels, 16, 8, runLength));
        CHECK(dds.GetFormat() == DxgiFormat::Bc6hUf16);
        CHECK(dds.GetAlphaMode() == DdsHeaderDxt10::kAlphaModeOpaque);
        const auto decoded = dds.Decode();
        // 1.0, 0.5, 0.5 and 3.0, 1.5, 0.5 as half floats.
        const std::int32_t left[] = {0x3C00, 0x3800, 0x3800};
        const std::int32_t right[] = {0x4200, 0x3E00, 0x3800};
        for (std::size_t c = 0; c < 3; ++c)
        {
            CHECK(std::abs(decoded[c] - left[c]) <= 64);
            CHECK(std::abs(decoded[15 * 4 + c] - right[c]) <= 64);
        }
    }
}

TEST_CASE("An EXR cooks into BC6H, or into half floats with its alpha")
{
    std::vector<float> pixels;
    for (int i = 0; i < 64; ++i)
    {
        pixels.insert(pixels.end(), {2.0f, 0.25f, 100.0f, 0.5f});
    }
    const std::vector<std::byte> file = TestImages::Exr(pixels, 8, 8);
    const DdsFile compressed = CookImage("Sun.exr", file);
    CHECK(compressed.GetFormat() == DxgiFormat::Bc6hUf16);
    const auto decoded = compressed.Decode();
    const std::int32_t expected[] = {0x4000, 0x3400, 0x5640};
    for (std::size_t c = 0; c < 3; ++c)
    {
        CHECK(std::abs(decoded[c] - expected[c]) <= 40);
    }

    reality::cooker::CookSettings settings;
    settings.texture.hdrFormat = "rgba16f";
    const DdsFile exact = CookImage("Sun.exr", file, settings);
    CHECK(exact.GetFormat() == DxgiFormat::R16G16B16A16Float);
    CHECK(exact.GetAlphaMode() == DdsHeaderDxt10::kAlphaModeStraight);
    const auto texels = exact.Decode(exact.GetMipCount() - 1);
    REQUIRE(texels.size() == 4);
    CHECK(texels == std::vector<std::int32_t>{0x4000, 0x3400, 0x5640, 0x3800});
}

TEST_CASE("Every block format can be chosen, and decodes close to the source")
{
    struct Case
    {
        const char* name;
        DxgiFormat format;
        int channels;
        int tolerance;
    };
    const Case cases[] = {
        {"bc1", DxgiFormat::Bc1UnormSrgb, 3, 10},  {"bc2", DxgiFormat::Bc2UnormSrgb, 4, 10},
        {"bc3", DxgiFormat::Bc3UnormSrgb, 4, 10},  {"bc7", DxgiFormat::Bc7UnormSrgb, 4, 6},
        {"rgba8", DxgiFormat::R8G8B8A8UnormSrgb, 4, 0},
    };
    auto pixels = TestImages::Gradient(kWidth, kHeight, true);
    for (const Case& test : cases)
    {
        CAPTURE(test.name);
        reality::cooker::CookSettings settings;
        settings.texture.colorFormat = test.name;
        auto source = pixels;
        if (std::string(test.name) == "bc1")
        {
            source = TestImages::Gradient(kWidth, kHeight); // BC1 has one bit of alpha.
        }
        const DdsFile dds = CookImage("A.png", TestImages::Png(source, kWidth, kHeight, 4), settings);
        CHECK(dds.GetFormat() == test.format);
        CHECK(Difference(dds.Decode(), source, test.channels) <= test.tolerance);
    }
}

TEST_CASE("BC1 punches through the alpha of color textures")
{
    std::vector<std::uint8_t> pixels;
    for (int i = 0; i < 16; ++i)
    {
        const bool hole = i % 3 == 0;
        pixels.insert(pixels.end(), {200, 100, 50, static_cast<std::uint8_t>(hole ? 0 : 255)});
    }
    reality::cooker::CookSettings settings;
    settings.texture.colorFormat = "bc1";
    const auto texels = CookImage("Leaf.png", TestImages::Png(pixels, 4, 4, 4), settings).Decode();
    for (std::size_t i = 0; i < 16; ++i)
    {
        CHECK(texels[i * 4 + 3] == (i % 3 == 0 ? 0 : 255));
        if (i % 3 != 0)
        {
            CHECK(std::abs(texels[i * 4] - 200) <= 5);
        }
    }
}

TEST_CASE("Mips are filtered in linear space and weighted by alpha")
{
    // Black and white average to the sRGB code of 0.5 linear, 188, not to 128. The transparent green
    // texels add nothing to the color.
    const std::vector<std::uint8_t> checker = {0, 0, 0, 255, 255, 255, 255, 255,
                                               255, 255, 255, 255, 0, 0, 0, 255};
    reality::cooker::CookSettings settings;
    settings.texture.colorFormat = "rgba8";
    const DdsFile dds = CookImage("C.png", TestImages::Png(checker, 2, 2, 4), settings);
    CHECK(dds.Decode(1) == std::vector<std::int32_t>{188, 188, 188, 255});

    const std::vector<std::uint8_t> holes = {255, 0, 0, 255, 0, 255, 0, 0, 0, 255, 0, 0, 255, 0, 0, 255};
    const DdsFile masked = CookImage("H.png", TestImages::Png(holes, 2, 2, 4), settings);
    CHECK(masked.Decode(1) == std::vector<std::int32_t>{255, 0, 0, 128});
}

TEST_CASE("Sizes that are not a power of two, and the largest dimension")
{
    const auto pixels = TestImages::Gradient(13, 7);
    const std::vector<std::byte> file = TestImages::Png(pixels, 13, 7, 4);
    const DdsFile odd = CookImage("Odd.png", file);
    CHECK(odd.GetWidth() == 13);
    CHECK(odd.GetMipCount() == 4);
    CHECK(odd.GetWidth(1) == 6);
    CHECK(odd.GetHeight(1) == 3);

    reality::cooker::CookSettings settings;
    settings.texture.maxDimension = 4;
    settings.texture.generateMips = false;
    const DdsFile small = CookImage("Odd.png", file, settings);
    CHECK(small.GetWidth() == 3);
    CHECK(small.GetHeight() == 1);
    CHECK(small.GetMipCount() == 1);
}
