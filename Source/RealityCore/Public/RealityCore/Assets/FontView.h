#pragma once

#include <RealityCore/Formats/AssetReadResult.h>
#include <RealityCore/Formats/AssetType.h>
#include <RealityCore/Formats/FontGlyph.h>
#include <RealityCore/Formats/FontInfo.h>
#include <RealityCore/Formats/FontKerning.h>

#include <cstddef>
#include <span>

namespace reality::core
{

// Reads a .rfont in place. An AssetView.
//
// Unlike a mesh, whoever lays out text needs it all the time: keep its AssetHandle. The atlas is another asset.
//
// Ownership: none; the file must outlive it and everything it returns. It never allocates.
// Threads: immutable once open.
class FontView
{
public:
    static constexpr AssetType kAssetType = AssetType::Font;

    FontView() noexcept = default; // Without glyphs: only valid to call Open.

    // All the checks of docs/formats/README.md and those of the comments of FontInfo, FontGlyph and FontKerning.
    //
    // file: aligned to AssetFileHeader::kSectionAlignment (asserted), as AssetBuffer is.
    [[nodiscard]] static AssetReadResult Open(std::span<const std::byte> file, FontView& view) noexcept;

    const FontInfo& GetInfo() const noexcept { return m_info; }
    std::span<const FontGlyph> GetGlyphs() const noexcept { return m_glyphs; }

    // By binary search. The fallback one if the font does not have it.
    const FontGlyph& GetGlyph(char32_t codepoint) const noexcept;

    // em to add between two characters. Zero for most of them.
    float GetKerning(char32_t left, char32_t right) const noexcept;

private:
    FontInfo m_info;
    std::span<const FontGlyph> m_glyphs;
    std::span<const FontKerning> m_kerning;
};

} // namespace reality::core
