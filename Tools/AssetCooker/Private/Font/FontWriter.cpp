#include <Font/FontWriter.h>

#include <RealityCore/Assets/AssetContainerWriter.h>
#include <RealityCore/Formats/AssetSectionRecord.h>
#include <RealityCore/Formats/FontFormat.h>
#include <RealityCore/Formats/FontSection.h>

#include <cstdint>

namespace reality::cooker
{

namespace
{

// -0.0 is written as +0.0 (docs/formats/README.md, "Salida determinista").
float Canonical(float value) noexcept
{
    return value == 0.0f ? 0.0f : value;
}

void Canonicalize(float (&values)[2]) noexcept
{
    values[0] = Canonical(values[0]);
    values[1] = Canonical(values[1]);
}

} // namespace

std::vector<std::byte> FontWriter::Write(const core::FontInfo& info, const std::vector<core::FontGlyph>& glyphs,
                                         const std::vector<core::FontKerning>& kerning)
{
    core::FontInfo cleanInfo = info;
    cleanInfo.m_descender = Canonical(cleanInfo.m_descender);
    std::vector<core::FontGlyph> cleanGlyphs = glyphs;
    for (core::FontGlyph& glyph : cleanGlyphs)
    {
        glyph.m_advance = Canonical(glyph.m_advance);
        Canonicalize(glyph.m_planeMin);
        Canonicalize(glyph.m_planeMax);
        Canonicalize(glyph.m_atlasMin);
        Canonicalize(glyph.m_atlasMax);
    }

    constexpr std::uint32_t kRequired = core::AssetSectionRecord::kFlagRequired;
    core::AssetContainerWriter writer;
    writer.AddArray(static_cast<std::uint32_t>(core::FontSection::Info), 0, kRequired,
                    std::vector<core::FontInfo>{cleanInfo});
    writer.AddArray(static_cast<std::uint32_t>(core::FontSection::Glyphs), 0, kRequired, cleanGlyphs);
    writer.AddArray(static_cast<std::uint32_t>(core::FontSection::Kerning), 0, kRequired, kerning);
    return writer.Build(core::FontFormat::kMagic, core::FontFormat::kVersion);
}

} // namespace reality::cooker
