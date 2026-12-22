#include "CookFixture.h"
#include "FontBuilder.h"

#include <Font/AtlasPacker.h>
#include <Font/FontCharset.h>

#include <RealityCore/Assets/AssetLoader.h>
#include <RealityCore/Assets/FontView.h>
#include <RealityCore/Assets/LooseAssetSource.h>
#include <RealityCore/Assets/TextureView.h>
#include <RealityCore/Hash/Fnv1a64.h>
#include <RealityCore/Platform/FileSystem.h>
#include <RealityCore/Threading/ThreadPool.h>

#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <format>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <vector>

using namespace reality;
using reality::cooker::AtlasPacker;
using reality::cooker::CookSettings;
using reality::cooker::FontCharset;

namespace
{

// A space, a square with a hole, a triangle, a disc of quadratic curves, '?', two overlapping squares ('x') and
// a square in the direction of CFF outlines ('r').
FontBuilder MakeFont()
{
    FontBuilder font;
    font.AddGlyph(' ', 250, {});
    font.AddGlyph('?', 500, {{{100, 0}, {100, 700}, {300, 700}, {300, 0}}});
    font.AddGlyph('A', 600,
                  {{{50, 0}, {50, 700}, {550, 700}, {550, 0}}, {{200, 200}, {400, 200}, {400, 500}, {200, 500}}});
    font.AddGlyph('V', 600, {{{0, 700}, {600, 700}, {300, 0}}});
    font.AddGlyph('o', 500,
                  {{{250, 0}, {0, 0, false}, {0, 250}, {0, 500, false}, {250, 500}, {500, 500, false}, {500, 250},
                    {500, 0, false}}});
    font.AddGlyph('r', 500, {{{100, 0}, {400, 0}, {400, 300}, {100, 300}}});
    font.AddGlyph('x', 600,
                  {{{0, 0}, {0, 400}, {400, 400}, {400, 0}}, {{200, 200}, {200, 600}, {600, 600}, {600, 200}}});
    font.AddKerning('A', 'V', -80);
    font.AddKerning('V', 'A', -40);
    return font;
}

// The cooked font and its atlas, loaded as the runtime does.
struct LoadedFont
{
    LoadedFont(const CookFixture& fixture, const std::string& stem)
    {
        core::AssetLoadError error = core::AssetLoadError::None;
        source = core::LooseAssetSource::Open(fixture.GetOutput(), error);
        REQUIRE(source != nullptr);
        workers = std::make_unique<core::ThreadPool>(2);
        loader = std::make_unique<core::AssetLoader>(*source, *workers);
        font = loader->Load<core::FontView>(core::AssetId::FromPath(stem + ".rfont"));
        loader->Wait(font);
        REQUIRE(font.Get() != nullptr);
        atlas = loader->Load<core::TextureView>(font.Get()->GetInfo().m_atlas);
        loader->Wait(atlas);
        REQUIRE(atlas.Get() != nullptr);
    }

    // The median of RGB, which is the distance, at a point of a glyph in em.
    float Sample(char32_t codepoint, float x, float y) const
    {
        const core::FontGlyph& glyph = font.Get()->GetGlyph(codepoint);
        const float u = (x - glyph.m_planeMin[0]) / (glyph.m_planeMax[0] - glyph.m_planeMin[0]);
        const float v = (glyph.m_planeMax[1] - y) / (glyph.m_planeMax[1] - glyph.m_planeMin[1]);
        const auto column = static_cast<std::size_t>(glyph.m_atlasMin[0] +
                                                     u * (glyph.m_atlasMax[0] - glyph.m_atlasMin[0]));
        const auto row = static_cast<std::size_t>(glyph.m_atlasMin[1] +
                                                  v * (glyph.m_atlasMax[1] - glyph.m_atlasMin[1]));
        const std::span<const std::byte> data = atlas.Get()->GetSubresource(0).m_texels;
        const std::size_t offset = (row * atlas.Get()->GetWidth() + column) * 4;
        std::array<int, 3> rgb{};
        for (std::size_t c = 0; c < 3; ++c)
        {
            rgb[c] = std::to_integer<int>(data[offset + c]);
        }
        std::sort(rgb.begin(), rgb.end());
        return static_cast<float>(rgb[1]) / 255.0f;
    }

    std::unique_ptr<core::LooseAssetSource> source;
    std::unique_ptr<core::ThreadPool> workers;
    std::unique_ptr<core::AssetLoader> loader;
    core::AssetHandle<core::FontView> font;
    core::AssetHandle<core::TextureView> atlas;
};

bool CookFont(CookFixture& fixture, const CookSettings& settings = {})
{
    fixture.Write("Fonts/Test.ttf", MakeFont().Build());
    const bool cooked = fixture.Cook(settings);
    INFO(fixture.GetErrors());
    return cooked;
}

std::map<std::string, std::uint64_t> Hashes(const CookFixture& fixture)
{
    std::map<std::string, std::uint64_t> hashes;
    for (const auto& [path, bytes] : fixture.ReadOutput())
    {
        hashes[path] = core::Fnv1a64::Hash(std::span<const std::byte>(bytes));
    }
    return hashes;
}

std::vector<std::byte> SandboxFont()
{
    const auto data = core::FileSystem::ReadBinary(std::filesystem::path(REALITY_SANDBOX_FONTS) / "DroidSansMono.ttf");
    REQUIRE(data);
    return *data;
}

} // namespace

TEST_CASE("Font charset: ranges")
{
    CHECK(FontCharset::Parse("41") == std::vector<char32_t>{U'A'});
    CHECK(FontCharset::Parse("43,41-42,42-43") == std::vector<char32_t>{U'A', U'B', U'C'});
    CHECK(FontCharset::Parse("10FFFF") == std::vector<char32_t>{U'\U0010FFFF'});
    for (const char* text : {"", ",", "41,", "4G", "0x41", " 41", "41-", "-41", "42-41", "110000", "D800",
                             "D000-E000", "41--42", "41-42-43"})
    {
        CAPTURE(text);
        CHECK_FALSE(FontCharset::Parse(text).has_value());
    }
}

TEST_CASE("Atlas packer: no overlaps, powers of two and limit")
{
    std::vector<glm::uvec2> sizes;
    for (std::uint32_t i = 0; i < 100; ++i)
    {
        sizes.emplace_back(i % 7 == 0 ? 0 : 5 + i % 13, 8 + i % 11);
    }
    const auto layout = AtlasPacker::Pack(sizes, 512);
    REQUIRE(layout);
    CHECK((layout->width == layout->height || layout->width == layout->height * 2));
    CHECK((layout->width & (layout->width - 1)) == 0);
    for (std::size_t a = 0; a < sizes.size(); ++a)
    {
        const glm::uvec2 first = layout->positions[a];
        if (sizes[a].x == 0)
        {
            CHECK(first == glm::uvec2{0});
            continue;
        }
        CHECK(first.x + sizes[a].x <= layout->width);
        CHECK(first.y + sizes[a].y <= layout->height);
        for (std::size_t b = a + 1; b < sizes.size(); ++b)
        {
            const glm::uvec2 second = layout->positions[b];
            // With one free texel between them.
            const bool apart = sizes[b].x == 0 || first.x + sizes[a].x < second.x ||
                               second.x + sizes[b].x < first.x || first.y + sizes[a].y < second.y ||
                               second.y + sizes[b].y < first.y;
            CHECK(apart);
        }
    }
    CHECK_FALSE(AtlasPacker::Pack(sizes, 32).has_value());
    CHECK_FALSE(AtlasPacker::Pack(std::vector<glm::uvec2>{{65, 1}}, 64).has_value());
    CHECK(AtlasPacker::Pack(std::vector<glm::uvec2>{{0, 0}}, 64).has_value());
}

TEST_CASE("Font cooking: round trip of metrics, glyphs, kerning and atlas")
{
    CookFixture fixture;
    REQUIRE(CookFont(fixture));
    const LoadedFont loaded(fixture, "Fonts/Test");
    const core::FontView& font = *loaded.font.Get();
    const core::FontInfo& info = font.GetInfo();

    CHECK(info.m_atlas == core::AssetId::FromPath("Fonts/Test/Atlas.dds"));
    CHECK(info.m_emSize == 48.0f);
    CHECK(info.m_distanceRange == 8.0f);
    CHECK(info.m_ascender == doctest::Approx(0.8f));
    CHECK(info.m_descender == doctest::Approx(-0.2f));
    CHECK(info.m_lineHeight == doctest::Approx(1.1f));
    CHECK(loaded.atlas.Get()->GetFormat() == core::DxgiFormat::R8G8B8A8Unorm);
    CHECK(loaded.atlas.Get()->GetMipCount() == 1);
    CHECK(loaded.atlas.Get()->GetWidth() == info.m_atlasWidth);
    CHECK(loaded.atlas.Get()->GetHeight() == info.m_atlasHeight);
    CHECK(loaded.source->Find(loaded.font.GetId())->m_dependencies.size() == 1);

    // Missing characters of the default set are skipped, and '?' stands for them.
    REQUIRE(font.GetGlyphs().size() == 7);
    CHECK(font.GetGlyph(U'B').m_codepoint == '?');
    CHECK(font.GetGlyph(U'\u20AC').m_codepoint == '?');
    CHECK(font.GetKerning(U'A', U'V') == doctest::Approx(-0.08f));
    CHECK(font.GetKerning(U'V', U'A') == doctest::Approx(-0.04f));
    CHECK(font.GetKerning(U'A', U'A') == 0.0f);

    const core::FontGlyph& space = font.GetGlyph(U' ');
    CHECK(space.m_advance == doctest::Approx(0.25f));
    CHECK(space.m_planeMax[0] == 0.0f);
    CHECK(space.m_atlasMax[0] == 0.0f);

    // Both rectangles include half of the range around the drawing, and have the same size.
    const core::FontGlyph& square = font.GetGlyph(U'A');
    CHECK(square.m_advance == doctest::Approx(0.6f));
    const float margin = 4.0f / 48.0f;
    CHECK(square.m_planeMin[0] <= 0.05f - margin + 1e-5f);
    CHECK(square.m_planeMax[1] >= 0.7f + margin - 1e-5f);
    for (const core::FontGlyph& glyph : font.GetGlyphs())
    {
        for (int axis = 0; axis < 2; ++axis)
        {
            CHECK((glyph.m_planeMax[axis] - glyph.m_planeMin[axis]) * 48.0f ==
                  doctest::Approx(glyph.m_atlasMax[axis] - glyph.m_atlasMin[axis]));
        }
    }

    // More than half inside, less outside; also in the hole, whatever the direction of the contours.
    CHECK(loaded.Sample(U'A', 0.12f, 0.35f) > 0.5f);
    CHECK(loaded.Sample(U'A', 0.3f, 0.35f) < 0.5f);
    CHECK(loaded.Sample(U'A', -0.02f, 0.35f) < 0.5f);
    CHECK(loaded.Sample(U'o', 0.25f, 0.25f) > 0.5f);
    CHECK(loaded.Sample(U'o', 0.02f, 0.48f) < 0.5f);
    CHECK(loaded.Sample(U'V', 0.3f, 0.6f) > 0.5f); // The rows go down.
    CHECK(loaded.Sample(U'V', 0.05f, 0.1f) < 0.5f);
    CHECK(loaded.Sample(U'r', 0.25f, 0.15f) > 0.5f); // Either direction.
    CHECK(loaded.Sample(U'r', 0.05f, 0.15f) < 0.5f);
    CHECK(loaded.Sample(U'x', 0.3f, 0.3f) > 0.5f); // Overlapping contours are a union.
    CHECK(loaded.Sample(U'x', 0.1f, 0.1f) > 0.5f);
    CHECK(loaded.Sample(U'x', 0.5f, 0.5f) > 0.5f);
    CHECK(loaded.Sample(U'x', 0.1f, 0.55f) < 0.5f);
}

TEST_CASE("Font cooking: the threads and the run do not change the bytes")
{
    CookSettings one;
    one.texture.workerCount = 1;
    CookSettings many;
    many.texture.workerCount = 7;
    CookFixture first;
    CookFixture second;
    first.Write("Fonts/Mono.ttf", SandboxFont());
    second.Write("Fonts/Mono.ttf", SandboxFont());
    REQUIRE(first.Cook(one));
    REQUIRE(second.Cook(many));
    CHECK(first.ReadOutput() == second.ReadOutput());
}

// The same bytes on Windows x64, Linux x64 and macOS ARM64. A change of the cooker, of msdfgen or of
// stb_truetype that changes them must update these.
TEST_CASE("The cooked fonts are those of every platform")
{
    CookFixture fixture;
    fixture.Write("Fonts/Mono.ttf", SandboxFont());
    REQUIRE(CookFont(fixture));
    const std::map<std::string, std::uint64_t> expected = {
        {"Assets.rmanifest", 0x98C3E6E384986866ull},
        {"Fonts/Mono.rfont", 0xDB68F8ADF8B9A207ull},
        {"Fonts/Mono/Atlas.dds", 0x54C2790B7BB19CF3ull},
        {"Fonts/Test.rfont", 0x0E9A3CFF8F8F69ECull},
        {"Fonts/Test/Atlas.dds", 0x6FF46C226A4FABFBull},
    };
    const auto actual = Hashes(fixture);
    for (const auto& [path, hash] : actual)
    {
        MESSAGE(std::format("{{\"{}\", 0x{:016X}ull}},", path, hash));
    }
    CHECK(actual == expected);
}

TEST_CASE("Font cooking: the font of Sandbox")
{
    CookFixture fixture;
    fixture.Write("Fonts/Mono.ttf", SandboxFont());
    REQUIRE(fixture.Cook());
    const LoadedFont loaded(fixture, "Fonts/Mono");
    const core::FontView& font = *loaded.font.Get();
    CHECK(font.GetGlyphs().size() >= 191); // ASCII and Latin-1 at least.
    CHECK(font.GetGlyph(U'\u00F1').m_codepoint == 0xF1);
    CHECK(font.GetGlyph(U'\u4E00').m_codepoint == font.GetGlyphs()[font.GetInfo().m_fallbackGlyph].m_codepoint);
    for (const core::FontGlyph& glyph : font.GetGlyphs()) // Monospaced.
    {
        CHECK(glyph.m_advance == font.GetGlyph(U'A').m_advance);
    }
    CHECK(font.GetKerning(U'A', U'V') == 0.0f);
    MESSAGE(std::format("{} glyphs, atlas {}x{}", font.GetGlyphs().size(), font.GetInfo().m_atlasWidth,
                        font.GetInfo().m_atlasHeight));
}

TEST_CASE("Font cooking: errors write nothing")
{
    const auto expectError = [](std::span<const std::byte> file, const CookSettings& settings, const char* text) {
        CookFixture fixture;
        fixture.Write("Bad.ttf", file);
        CHECK_FALSE(fixture.Cook(settings));
        CAPTURE(fixture.GetErrors());
        CHECK(fixture.GetErrors().find(text) != std::string::npos);
        CHECK(fixture.ReadOutput().empty());
    };
    const std::vector<std::byte> valid = MakeFont().Build();

    CookSettings settings;
    expectError(std::as_bytes(std::span("not a font at all")), settings, "not a TrueType");
    expectError(std::as_bytes(std::span("ttcf0123456789")), settings, "collections");
    expectError(std::span(valid).first(40), settings, "damaged");
    expectError(std::span(valid).first(valid.size() - 40), settings, "damaged");
    for (std::size_t table = 0; table < 7; ++table) // A table that points outside of the file.
    {
        std::vector<std::byte> damaged = valid;
        damaged[12 + table * 16 + 8] = std::byte{0x7F};
        expectError(damaged, settings, "damaged");
    }

    settings.font.characters = "nothing";
    expectError(valid, settings, "sys.Cooker.Font.Characters");
    settings.font.characters = "4E00-4E10";
    expectError(valid, settings, "none of the characters");
    settings = {};
    settings.font.maxAtlasDimension = 64;
    expectError(valid, settings, "do not fit");
}

TEST_CASE("Font cooking: a font of spaces only")
{
    CookFixture fixture;
    FontBuilder builder;
    builder.AddGlyph(' ', 250, {});
    fixture.Write("Space.ttf", builder.Build());
    REQUIRE(fixture.Cook());
    const LoadedFont loaded(fixture, "Space");
    CHECK(loaded.font.Get()->GetGlyph(U'x').m_codepoint == ' ');
    CHECK(loaded.atlas.Get()->GetWidth() == 1);
}
