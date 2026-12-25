#include <Cook/FontCooker.h>

#include <Cache/CookVersions.h>
#include <Font/AtlasPacker.h>
#include <Font/FontCharset.h>
#include <Font/FontReader.h>
#include <Font/FontWriter.h>
#include <Font/MsdfGenerator.h>
#include <Texture/TextureEncoder.h>

#include <RealityCore/Formats/DdsFileHeader.h>
#include <RealityCore/Formats/FontFormat.h>
#include <RealityCore/Hash/Fnv1a64.h>
#include <RealityCore/Platform/FileSystem.h>
#include <RealityCore/Platform/Paths.h>

#include <algorithm>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <system_error>
#include <utility>

namespace reality::cooker
{

namespace
{

// Glyphs per task: enough work to be worth the queue.
constexpr std::size_t kGlyphsPerTask = 8;

// Before any field is allocated: whether the glyphs can fit in an atlas at all.
bool CanFit(const ImportedFont& font, const FontSettings& settings)
{
    const double limit = settings.maxAtlasDimension;
    const double emSize = settings.emSize;
    double area = 0.0;
    for (const ImportedGlyph& glyph : font.glyphs)
    {
        if (glyph.contours.empty())
        {
            continue;
        }
        glm::dvec2 low = glyph.contours.front().front().end;
        glm::dvec2 high = low;
        glm::dvec2 endLow = low;
        glm::dvec2 endHigh = low;
        for (const auto& contour : glyph.contours)
        {
            for (const GlyphSegment& segment : contour)
            {
                endLow = glm::min(endLow, segment.end);
                endHigh = glm::max(endHigh, segment.end);
                low = glm::min(low, segment.end);
                high = glm::max(high, segment.end);
                if (segment.controlCount >= 1)
                {
                    low = glm::min(low, segment.control0);
                    high = glm::max(high, segment.control0);
                }
                if (segment.controlCount >= 2)
                {
                    low = glm::min(low, segment.control1);
                    high = glm::max(high, segment.control1);
                }
            }
        }
        // The control points bound the field from above, and the ends of the segments from below.
        const glm::dvec2 largest = (high - low) * emSize + double{settings.distanceRange};
        const glm::dvec2 smallest = (endHigh - endLow) * emSize + double{settings.distanceRange};
        if (largest.x > limit || largest.y > limit)
        {
            return false;
        }
        area += smallest.x * smallest.y;
    }
    return area <= limit * limit;
}

// Empty if the memory runs out. The result does not depend on the pool.
std::optional<std::vector<GlyphBitmap>> GenerateFields(const ImportedFont& font, const FontSettings& settings,
                                                       core::ThreadPool& pool)
{
    std::vector<GlyphBitmap> bitmaps(font.glyphs.size());
    std::atomic<bool> failed{false};
    std::vector<core::TaskHandle> tasks;
    for (std::size_t first = 0; first < bitmaps.size(); first += kGlyphsPerTask)
    {
        const std::size_t end = std::min(first + kGlyphsPerTask, bitmaps.size());
        tasks.push_back(pool.Submit([&font, &settings, &bitmaps, &failed, first, end]() noexcept {
            try
            {
                for (std::size_t i = first; i < end; ++i)
                {
                    bitmaps[i] = MsdfGenerator::Generate(font.glyphs[i], settings);
                }
            }
            catch (...) // A task must not throw.
            {
                failed = true;
            }
        }));
    }
    for (const core::TaskHandle task : tasks)
    {
        pool.Wait(task);
    }
    if (failed)
    {
        return std::nullopt;
    }
    return bitmaps;
}

std::uint32_t FindFallback(const std::vector<core::FontGlyph>& glyphs)
{
    for (const std::uint32_t codepoint : {0xFFFDu, static_cast<std::uint32_t>('?')})
    {
        for (std::size_t i = 0; i < glyphs.size(); ++i)
        {
            if (glyphs[i].m_codepoint == codepoint)
            {
                return static_cast<std::uint32_t>(i);
            }
        }
    }
    for (std::size_t i = 0; i < glyphs.size(); ++i)
    {
        if (glyphs[i].m_planeMax[0] > glyphs[i].m_planeMin[0])
        {
            return static_cast<std::uint32_t>(i);
        }
    }
    return 0;
}

// The atlas is always linear rgba8 without mips: block compression breaks the edges of the field.
std::vector<std::byte> EncodeAtlas(const DecodedImage& image, const TextureSettings& textures, core::ThreadPool& pool,
                                   std::vector<std::string>& warnings)
{
    TextureSettings settings = textures;
    settings.dataFormat = "rgba8";
    settings.generateMips = false;
    settings.alphaWeightedMips = false;
    settings.maxDimension = core::DdsFileHeader::kMaxDimension2D; // Never filtered down.
    return TextureEncoder::Encode(image, TextureVariant::Data, false, settings, pool, warnings);
}

} // namespace

std::vector<CookedAsset> FontCooker::Cook(const std::filesystem::path& sourceRoot, const std::string& relativePath,
                                          const std::string& identity, const CookSettings& settings,
                                          std::vector<std::byte> settingsKey, const CookCache& cache,
                                          core::ThreadPool& pool, CookReport& report)
{
    const FontSettings& options = settings.font;
    const auto characters = FontCharset::Parse(options.characters);
    if (!characters)
    {
        report.AddError("sys.Cooker.Font.Characters is \"" + options.characters +
                        "\": expected code points in hexadecimal and ranges, such as \"20-7E,2026\", "
                        "without surrogates");
        return {};
    }

    const auto relative = core::Paths::FromUtf8(relativePath);
    const std::filesystem::path file = relative ? sourceRoot / *relative : std::filesystem::path();
    std::error_code error;
    const std::uintmax_t size = std::filesystem::file_size(file, error);
    if (error || size > settings.maxSourceBytes)
    {
        report.AddError(error ? "cannot read the file" : "the file is larger than sys.Cooker.MaxSourceFileMB");
        return {};
    }
    const auto data = core::FileSystem::ReadBinary(file);
    if (!data)
    {
        report.AddError("cannot read the file");
        return {};
    }

    CookCacheRecord record;
    record.path = identity + ".rfont";
    record.type = core::AssetType::Font;
    record.formatVersion = core::FontFormat::kVersion;
    record.cookVersion = CookVersions::kFont;
    record.inputs.push_back({{}, data->size(), core::Fnv1a64::Hash(std::span<const std::byte>(*data))});
    record.settings = std::move(settingsKey);
    CookCacheRecord atlasRecord = record;
    atlasRecord.path = identity + "/Atlas.dds";
    atlasRecord.type = core::AssetType::Texture;
    atlasRecord.formatVersion = 0;
    {
        std::optional<CookedAsset> cached = cache.Find(record);
        std::optional<CookedAsset> cachedAtlas = cache.Find(atlasRecord);
        if (cached && cachedAtlas)
        {
            report.AddCacheResult(true);
            report.AddCacheResult(true);
            for (const std::string& warning : cachedAtlas->warnings)
            {
                report.AddWarning(warning);
            }
            std::vector<CookedAsset> assets;
            assets.push_back(std::move(*cached));
            assets.push_back(std::move(*cachedAtlas));
            for (CookedAsset& asset : assets)
            {
                asset.source = relativePath;
            }
            return assets;
        }
    }
    report.AddCacheResult(false);
    report.AddCacheResult(false);

    std::string message;
    const std::optional<ImportedFont> font = FontReader::Read(*data, *characters, message);
    if (!font)
    {
        report.AddError(message);
        return {};
    }

    const std::string tooLarge = "the glyphs do not fit in an atlas of " + std::to_string(options.maxAtlasDimension) +
                                 ": raise sys.Cooker.Font.MaxAtlasDimension, or reduce EmSize or Characters";
    if (!CanFit(*font, options))
    {
        report.AddError(tooLarge);
        return {};
    }
    const auto bitmaps = GenerateFields(*font, options, pool);
    if (!bitmaps)
    {
        report.AddError("out of memory while generating the distance fields");
        return {};
    }
    std::vector<glm::uvec2> sizes;
    for (const GlyphBitmap& bitmap : *bitmaps)
    {
        sizes.emplace_back(bitmap.width, bitmap.height);
    }
    const std::optional<AtlasLayout> layout = AtlasPacker::Pack(sizes, options.maxAtlasDimension);
    if (!layout)
    {
        report.AddError(tooLarge);
        return {};
    }

    // Black, far outside of every glyph, where there is none.
    DecodedImage image;
    image.width = layout->width;
    image.height = layout->height;
    image.rgba.assign(std::size_t{image.width} * image.height * 4, 0.0f);
    for (std::size_t i = 3; i < image.rgba.size(); i += 4)
    {
        image.rgba[i] = 1.0f;
    }

    std::vector<core::FontGlyph> glyphs;
    for (std::size_t i = 0; i < font->glyphs.size(); ++i)
    {
        const GlyphBitmap& bitmap = (*bitmaps)[i];
        core::FontGlyph glyph;
        glyph.m_codepoint = static_cast<std::uint32_t>(font->glyphs[i].codepoint);
        glyph.m_advance = font->glyphs[i].advance;
        if (bitmap.width != 0)
        {
            const glm::uvec2 position = layout->positions[i];
            for (std::uint32_t y = 0; y < bitmap.height; ++y)
            {
                for (std::uint32_t x = 0; x < bitmap.width; ++x)
                {
                    const std::size_t from = (std::size_t{y} * bitmap.width + x) * 3;
                    const std::size_t to = (std::size_t{position.y + y} * image.width + position.x + x) * 4;
                    std::copy_n(bitmap.rgb.begin() + static_cast<std::ptrdiff_t>(from), 3,
                                image.rgba.begin() + static_cast<std::ptrdiff_t>(to));
                }
            }
            glyph.m_planeMin[0] = bitmap.planeMin.x;
            glyph.m_planeMin[1] = bitmap.planeMin.y;
            glyph.m_planeMax[0] = bitmap.planeMax.x;
            glyph.m_planeMax[1] = bitmap.planeMax.y;
            glyph.m_atlasMin[0] = static_cast<float>(position.x);
            glyph.m_atlasMin[1] = static_cast<float>(position.y);
            glyph.m_atlasMax[0] = static_cast<float>(position.x + bitmap.width);
            glyph.m_atlasMax[1] = static_cast<float>(position.y + bitmap.height);
        }
        glyphs.push_back(glyph);
    }

    CookedAsset atlas;
    atlas.path = atlasRecord.path;
    atlas.type = atlasRecord.type;
    atlas.source = relativePath;
    atlas.bytes = EncodeAtlas(image, settings.texture, pool, atlas.warnings);
    for (const std::string& warning : atlas.warnings)
    {
        report.AddWarning(warning);
    }

    core::FontInfo info;
    info.m_atlas = core::AssetId::FromPath(atlas.path);
    info.m_atlasWidth = image.width;
    info.m_atlasHeight = image.height;
    info.m_emSize = options.emSize;
    info.m_distanceRange = options.distanceRange;
    info.m_ascender = font->ascender;
    info.m_descender = font->descender;
    info.m_lineHeight = font->lineHeight;
    info.m_fallbackGlyph = FindFallback(glyphs);

    CookedAsset cooked;
    cooked.path = record.path;
    cooked.type = record.type;
    cooked.source = relativePath;
    cooked.dependencies = {info.m_atlas};
    cooked.bytes = FontWriter::Write(info, glyphs, font->kerning);
    cache.Store(record, cooked);
    cache.Store(atlasRecord, atlas);

    std::vector<CookedAsset> assets;
    assets.push_back(std::move(cooked));
    assets.push_back(std::move(atlas));
    return assets;
}

} // namespace reality::cooker
