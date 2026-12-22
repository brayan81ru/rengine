#include "AssetImage.h"

#include <RealityCore/Assets/FontView.h>
#include <RealityCore/Formats/FontFormat.h>
#include <RealityCore/Formats/FontSection.h>

#include <doctest/doctest.h>

#include <limits>
#include <utility>
#include <vector>

using namespace reality::core;

namespace
{

constexpr auto kCorrupt = AssetReadResult::Corrupt;
constexpr auto kUnsupported = AssetReadResult::UnsupportedFeature;
constexpr float kNan = std::numeric_limits<float>::quiet_NaN();

// A space, "A", "V" and the replacement character, with one kerning pair.
struct TestFont
{
    FontInfo info{AssetId{7}, 64, 32, 48.0f, 8.0f, 0.9f, -0.2f, 1.2f, 3};
    std::vector<FontGlyph> glyphs{
        {0x20, 0.5f, {}, {}, {}, {}},
        {'A', 0.6f, {0.0f, -0.1f}, {0.5f, 0.7f}, {0.0f, 0.0f}, {24.0f, 32.0f}},
        {'V', 0.6f, {0.0f, -0.1f}, {0.5f, 0.7f}, {25.0f, 0.0f}, {49.0f, 32.0f}},
        {0xFFFD, 0.6f, {0.0f, 0.0f}, {0.25f, 0.25f}, {50.0f, 0.0f}, {64.0f, 14.0f}},
    };
    std::vector<FontKerning> kerning{{'A', 'V', -0.1f}, {'V', 'A', -0.05f}};

    AssetImage MakeImage() const
    {
        AssetImage image;
        image.SetArray(FontSection::Info, std::vector<FontInfo>{info});
        image.SetArray(FontSection::Glyphs, glyphs);
        if (!kerning.empty())
        {
            image.SetArray(FontSection::Kerning, kerning);
        }
        return image;
    }

    static std::vector<std::byte> Build(const AssetImage& image)
    {
        return image.Build(FontFormat::kMagic, FontFormat::kVersion);
    }
};

AssetReadResult Open(const std::vector<std::byte>& file)
{
    const AssetBuffer buffer = AssetImage::ToBuffer(file);
    FontView view;
    return FontView::Open(buffer.GetBytes(), view);
}

AssetReadResult With(void (*change)(TestFont&))
{
    TestFont font;
    change(font);
    return Open(TestFont::Build(font.MakeImage()));
}

} // namespace

TEST_CASE("FontView: glyphs, fallback and kerning")
{
    const AssetBuffer buffer = AssetImage::ToBuffer(TestFont::Build(TestFont().MakeImage()));
    FontView view;
    REQUIRE(FontView::Open(buffer.GetBytes(), view) == AssetReadResult::Success);
    CHECK(view.GetInfo().m_atlas == AssetId{7});
    REQUIRE(view.GetGlyphs().size() == 4);
    CHECK(view.GetGlyph(U'A').m_codepoint == 'A');
    CHECK(view.GetGlyph(U' ').m_advance == 0.5f);
    CHECK(view.GetGlyph(U'B').m_codepoint == 0xFFFD);
    CHECK(view.GetGlyph(U'\0').m_codepoint == 0xFFFD);
    CHECK(view.GetGlyph(U'\U0010FFFF').m_codepoint == 0xFFFD);
    CHECK(view.GetKerning(U'A', U'V') == -0.1f);
    CHECK(view.GetKerning(U'V', U'A') == -0.05f);
    CHECK(view.GetKerning(U'A', U'A') == 0.0f);
    CHECK(view.GetKerning(U'V', U'V') == 0.0f);
    CHECK(view.GetKerning(U'Z', U'Z') == 0.0f);
}

TEST_CASE("FontView: the kerning is optional")
{
    CHECK(With([](TestFont& f) { f.kerning.clear(); }) == AssetReadResult::Success);
}

TEST_CASE("FontView: info")
{
    CHECK(With([](TestFont& f) { f.info.m_atlas = {}; }) == kCorrupt);
    CHECK(With([](TestFont& f) { f.info.m_atlasWidth = 0; }) == kCorrupt);
    CHECK(With([](TestFont& f) { f.info.m_atlasHeight = 0; }) == kCorrupt);
    CHECK(With([](TestFont& f) { f.info.m_emSize = 0.0f; }) == kCorrupt);
    CHECK(With([](TestFont& f) { f.info.m_distanceRange = -1.0f; }) == kCorrupt);
    CHECK(With([](TestFont& f) { f.info.m_ascender = 0.0f; }) == kCorrupt);
    CHECK(With([](TestFont& f) { f.info.m_descender = 0.1f; }) == kCorrupt);
    CHECK(With([](TestFont& f) { f.info.m_descender = 0.0f; }) == AssetReadResult::Success);
    CHECK(With([](TestFont& f) { f.info.m_lineHeight = kNan; }) == kCorrupt);
    CHECK(With([](TestFont& f) { f.info.m_fallbackGlyph = 4; }) == kCorrupt);

    AssetImage image = TestFont().MakeImage();
    image.SetArray(FontSection::Info, std::vector<FontInfo>(2, TestFont().info));
    CHECK(Open(TestFont::Build(image)) == kCorrupt);
    image.Remove(static_cast<std::uint32_t>(FontSection::Info));
    CHECK(Open(TestFont::Build(image)) == kCorrupt);
    image = TestFont().MakeImage();
    image.Remove(static_cast<std::uint32_t>(FontSection::Glyphs));
    CHECK(Open(TestFont::Build(image)) == kCorrupt);
}

TEST_CASE("FontView: glyphs")
{
    CHECK(With([](TestFont& f) { std::swap(f.glyphs[1], f.glyphs[2]); }) == kCorrupt);
    CHECK(With([](TestFont& f) { f.glyphs[2].m_codepoint = 'A'; }) == kCorrupt);
    CHECK(With([](TestFont& f) { f.glyphs[3].m_codepoint = 0x110000; }) == kCorrupt);
    CHECK(With([](TestFont& f) { f.glyphs[3].m_codepoint = 0xD800; }) == kCorrupt);
    CHECK(With([](TestFont& f) { f.glyphs[1].m_advance = -0.1f; }) == kCorrupt);
    CHECK(With([](TestFont& f) { f.glyphs[1].m_advance = kNan; }) == kCorrupt);
    CHECK(With([](TestFont& f) { f.glyphs[1].m_planeMin[0] = 1.0f; }) == kCorrupt);
    CHECK(With([](TestFont& f) { f.glyphs[1].m_planeMax[1] = kNan; }) == kCorrupt);
    CHECK(With([](TestFont& f) { f.glyphs[1].m_atlasMin[0] = -1.0f; }) == kCorrupt);
    CHECK(With([](TestFont& f) { f.glyphs[1].m_atlasMax[0] = 65.0f; }) == kCorrupt);
    CHECK(With([](TestFont& f) { f.glyphs[1].m_atlasMax[1] = 33.0f; }) == kCorrupt);
    CHECK(With([](TestFont& f) { f.glyphs[1].m_atlasMin[1] = 40.0f; }) == kCorrupt);
    CHECK(With([](TestFont& f) { f.glyphs[0].m_atlasMax[0] = 3.0f; }) == kCorrupt); // Half a drawing.
}

TEST_CASE("FontView: kerning")
{
    CHECK(With([](TestFont& f) { std::swap(f.kerning[0], f.kerning[1]); }) == kCorrupt);
    CHECK(With([](TestFont& f) { f.kerning[1] = f.kerning[0]; }) == kCorrupt);
    CHECK(With([](TestFont& f) { f.kerning[0].m_right = 'B'; }) == kCorrupt);
    CHECK(With([](TestFont& f) { f.kerning[1].m_left = 'Z'; }) == kCorrupt);
    CHECK(With([](TestFont& f) { f.kerning[0].m_advance = 0.0f; }) == kCorrupt);
    CHECK(With([](TestFont& f) { f.kerning[0].m_advance = std::numeric_limits<float>::infinity(); }) == kCorrupt);
}

TEST_CASE("FontView: damaged files")
{
    const std::vector<std::byte> valid = TestFont::Build(TestFont().MakeImage());
    for (std::size_t size = 0; size < valid.size(); ++size)
    {
        CAPTURE(size);
        CHECK(Open({valid.begin(), valid.begin() + static_cast<std::ptrdiff_t>(size)}) != AssetReadResult::Success);
    }
    // Every byte that is not padding is covered by a check.
    const AssetSectionRecord last = AssetImage::GetRecord(valid, 2);
    std::vector<std::byte> damaged = valid;
    damaged[static_cast<std::size_t>(last.m_offset)] ^= std::byte{1};
    CHECK(Open(damaged) == kCorrupt);

    std::vector<std::byte> otherMagic = valid;
    otherMagic[0] ^= std::byte{1};
    CHECK(Open(otherMagic) == AssetReadResult::WrongFormat);
    CHECK(Open(TestFont().MakeImage().Build(FontFormat::kMagic, FontFormat::kVersion + 1)) ==
          AssetReadResult::UnsupportedVersion);

    AssetImage unknown = TestFont().MakeImage();
    const std::vector<std::uint32_t> data{1};
    unknown.SetArray(99u, data);
    CHECK(Open(TestFont::Build(unknown)) == kUnsupported);

    // The view only changes on success.
    const AssetBuffer buffer = AssetImage::ToBuffer(damaged);
    FontView view;
    CHECK(FontView::Open(buffer.GetBytes(), view) == kCorrupt);
    CHECK(view.GetGlyphs().empty());
}
