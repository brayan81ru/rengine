#include <Texture/TiffReader.h>

#include <Texture/HalfFloat.h>
#include <Texture/ImageSizeLimit.h>
#include <Texture/TiffLzwDecoder.h>

#include <libdeflate.h>

#include <algorithm>
#include <array>
#include <bit>
#include <cstring>
#include <map>
#include <memory>
#include <vector>

namespace reality::cooker
{

namespace
{

constexpr std::uint32_t kMaxSamplesPerPixel = 8;
constexpr std::uint32_t kMaxTagCount = 4096;
// The tags that are read. The others are not stored: a hostile file could repeat huge ones.
constexpr std::array<std::uint32_t, 18> kUsedTags = {256, 257, 258, 259, 262, 273, 274, 277, 278,
                                                     279, 284, 317, 320, 322, 323, 324, 325, 338};
constexpr std::uint32_t kSampleFormatTag = 339;

// The values of the tags of the first directory, all of them integers.
class Directory
{
public:
    Directory(std::span<const std::byte> file, bool bigEndian) : m_file(file), m_bigEndian(bigEndian) {}

    // Unsigned value of size bytes. The caller checks the bounds.
    std::uint32_t Value(std::size_t offset, std::size_t size) const noexcept
    {
        std::uint32_t value = 0;
        for (std::size_t i = 0; i < size; ++i)
        {
            const std::size_t byte = m_bigEndian ? i : size - 1 - i;
            value = (value << 8) | std::to_integer<std::uint32_t>(m_file[offset + byte]);
        }
        return value;
    }

    bool Read(std::size_t offset)
    {
        if (offset > m_file.size() || m_file.size() - offset < 2)
        {
            return false;
        }
        const std::uint32_t count = Value(offset, 2);
        offset += 2;
        if (count > kMaxTagCount || (m_file.size() - offset) / 12 < count)
        {
            return false;
        }
        for (std::uint32_t i = 0; i < count; ++i, offset += 12)
        {
            const std::uint32_t tag = Value(offset, 2);
            const std::uint32_t type = Value(offset + 2, 2);
            const std::uint32_t number = Value(offset + 4, 4);
            const std::size_t size = type == 1 ? 1 : type == 3 ? 2 : type == 4 ? 4 : 0;
            if (size == 0 || (tag != kSampleFormatTag && std::find(kUsedTags.begin(), kUsedTags.end(), tag) == kUsedTags.end()))
            {
                continue; // Text, rationals and the like: nothing that the pixels need.
            }
            if (number > m_file.size() / size)
            {
                return false;
            }
            const std::size_t bytes = number * size;
            const std::size_t data = bytes <= 4 ? offset + 8 : Value(offset + 8, 4);
            if (data > m_file.size() || bytes > m_file.size() - data)
            {
                return false;
            }
            std::vector<std::uint32_t>& values = m_tags[tag];
            values.resize(number);
            for (std::uint32_t v = 0; v < number; ++v)
            {
                values[v] = Value(data + v * size, size);
            }
        }
        return true;
    }

    const std::vector<std::uint32_t>* Find(std::uint32_t tag) const
    {
        const auto found = m_tags.find(tag);
        return found != m_tags.end() && !found->second.empty() ? &found->second : nullptr;
    }

    std::uint32_t Get(std::uint32_t tag, std::uint32_t fallback) const
    {
        const auto* values = Find(tag);
        return values != nullptr ? values->front() : fallback;
    }

private:
    std::span<const std::byte> m_file;
    bool m_bigEndian;
    std::map<std::uint32_t, std::vector<std::uint32_t>> m_tags;
};

bool Unpack(std::uint32_t compression, std::span<const std::byte> data, std::span<std::byte> out)
{
    if (compression == 1)
    {
        if (data.size() < out.size())
        {
            return false;
        }
        std::memcpy(out.data(), data.data(), out.size());
        return true;
    }
    if (compression == 5)
    {
        return TiffLzwDecoder::Decode(data, out);
    }
    if (compression == 8 || compression == 32946)
    {
        const std::unique_ptr<libdeflate_decompressor, void (*)(libdeflate_decompressor*)> decompressor(
            libdeflate_alloc_decompressor(), &libdeflate_free_decompressor);
        std::size_t size = 0;
        return decompressor &&
               libdeflate_zlib_decompress(decompressor.get(), data.data(), data.size(), out.data(), out.size(),
                                          &size) == LIBDEFLATE_SUCCESS &&
               size == out.size();
    }
    // PackBits.
    std::size_t read = 0;
    std::size_t written = 0;
    while (written < out.size())
    {
        if (read >= data.size())
        {
            return false;
        }
        const auto header = std::to_integer<std::uint32_t>(data[read++]);
        if (header == 128)
        {
            continue;
        }
        const bool repeated = header > 128;
        const std::size_t count = repeated ? 257 - header : header + 1;
        if (count > out.size() - written || (repeated ? 1 : count) > data.size() - read)
        {
            return false;
        }
        for (std::size_t i = 0; i < count; ++i)
        {
            out[written++] = data[repeated ? read : read + i];
        }
        read += repeated ? 1 : count;
    }
    return true;
}

} // namespace

std::optional<DecodedImage> TiffReader::Read(std::span<const std::byte> file, std::uint64_t maxPixels,
                                             std::string& error)
{
    const auto fail = [&error](const char* reason) -> std::optional<DecodedImage> {
        error = std::string("corrupt or unsupported TIFF: ") + reason;
        return std::nullopt;
    };
    if (file.size() < 8 || file[0] != file[1] || (file[0] != std::byte{'I'} && file[0] != std::byte{'M'}))
    {
        return fail("it is not a TIFF file");
    }
    const bool bigEndian = file[0] == std::byte{'M'};
    Directory directory(file, bigEndian);
    if (directory.Value(2, 2) != 42)
    {
        return fail("only the classic format is supported, not BigTIFF");
    }
    if (!directory.Read(directory.Value(4, 4)))
    {
        return fail("the image directory is outside the file");
    }

    const std::uint32_t width = directory.Get(256, 0);
    const std::uint32_t height = directory.Get(257, 0);
    const std::uint32_t bits = directory.Get(258, 1);
    const std::uint32_t compression = directory.Get(259, 1);
    const std::uint32_t photometric = directory.Get(262, 1);
    const std::uint32_t samples = directory.Get(277, 1);
    const std::uint32_t predictor = directory.Get(317, 1);
    const std::uint32_t sampleFormat = directory.Get(339, 1);
    const bool isFloat = sampleFormat == 3;
    if (!ImageSizeLimit::Check(width, height, maxPixels, error))
    {
        return std::nullopt;
    }
    if (samples == 0 || samples > kMaxSamplesPerPixel || (sampleFormat != 1 && !isFloat) ||
        !(isFloat ? bits == 16 || bits == 32 : bits == 8 || bits == 16))
    {
        return fail("only 8 and 16 bit integer and 16 and 32 bit floating point samples are supported");
    }
    if (const auto* all = directory.Find(258);
        all != nullptr && std::any_of(all->begin(), all->end(), [bits](std::uint32_t b) { return b != bits; }))
    {
        return fail("the samples do not have the same size");
    }
    if (compression != 1 && compression != 5 && compression != 8 && compression != 32946 && compression != 32773)
    {
        return fail("unsupported compression (only none, PackBits, LZW and Deflate)");
    }
    if (predictor != 1 && (predictor != 2 || isFloat))
    {
        return fail("unsupported predictor");
    }
    if (directory.Get(274, 1) != 1 || (samples > 1 && directory.Get(284, 1) != 1))
    {
        return fail("rotated images and separate planes are not supported");
    }
    const std::uint32_t colorSamples = photometric == 2 ? 3u : 1u;
    if (photometric > 3 || samples < colorSamples || (photometric == 3 && (bits != 8 || isFloat)))
    {
        return fail("only gray, RGB and 8 bit palette images are supported");
    }
    const auto* colorMap = directory.Find(320);
    if (photometric == 3 && (colorMap == nullptr || colorMap->size() != 3 * 256))
    {
        return fail("the color map is missing");
    }

    // Strips are tiles as wide as the image.
    const bool tiled = directory.Find(324) != nullptr;
    const std::uint32_t blockWidth = tiled ? directory.Get(322, 0) : width;
    const std::uint32_t blockHeight =
        tiled ? directory.Get(323, 0) : std::min(directory.Get(278, height), height);
    const auto* offsets = directory.Find(tiled ? 324 : 273);
    const auto* sizes = directory.Find(tiled ? 325 : 279);
    if (blockWidth == 0 || blockHeight == 0 || blockWidth > std::max(width, 4096u) ||
        blockHeight > std::max(height, 4096u) || offsets == nullptr || sizes == nullptr)
    {
        return fail("the strips or tiles are not described");
    }
    const std::uint64_t across = (std::uint64_t{width} + blockWidth - 1) / blockWidth;
    const std::uint64_t down = (std::uint64_t{height} + blockHeight - 1) / blockHeight;
    if (offsets->size() != across * down || sizes->size() != offsets->size())
    {
        return fail("the number of strips or tiles is wrong");
    }

    const std::size_t sampleSize = bits / 8;
    const std::size_t rowSize = std::size_t{blockWidth} * samples * sampleSize;
    if (rowSize * blockHeight > std::max<std::uint64_t>(maxPixels, 4096ull * 4096ull) * samples * sampleSize)
    {
        return fail("a tile is too large");
    }
    DecodedImage image;
    image.width = width;
    image.height = height;
    image.isFloat = isFloat;
    image.isGray = photometric < 2;
    image.rgba.resize(static_cast<std::size_t>(width) * height * 4);
    // Extra sample 1 is alpha already multiplied into the color; textures store it straight.
    const bool hasAlpha = photometric != 3 && samples > colorSamples;
    const bool associated = hasAlpha && directory.Get(338, 0) == 1;

    std::vector<std::byte> block;
    for (std::size_t index = 0; index < offsets->size(); ++index)
    {
        const std::size_t x0 = (index % across) * blockWidth;
        const std::size_t y0 = (index / across) * blockHeight;
        const std::size_t rows = tiled ? blockHeight : std::min<std::size_t>(blockHeight, height - y0);
        const std::size_t offset = (*offsets)[index];
        const std::size_t size = (*sizes)[index];
        block.resize(rowSize * rows);
        if (offset > file.size() || size > file.size() - offset ||
            !Unpack(compression, file.subspan(offset, size), block))
        {
            return fail("a strip or tile is truncated or damaged");
        }
        for (std::size_t row = 0; row < rows && y0 + row < height; ++row)
        {
            std::vector<std::uint32_t> values(std::size_t{blockWidth} * samples);
            const std::byte* source = block.data() + row * rowSize;
            for (std::size_t i = 0; i < values.size(); ++i)
            {
                std::uint32_t value = 0;
                for (std::size_t b = 0; b < sampleSize; ++b)
                {
                    const std::size_t byte = bigEndian ? b : sampleSize - 1 - b;
                    value = (value << 8) | std::to_integer<std::uint32_t>(source[i * sampleSize + byte]);
                }
                if (predictor == 2 && i >= samples)
                {
                    value = (value + values[i - samples]) & (bits == 8 ? 0xFFu : 0xFFFFu);
                }
                values[i] = value;
            }
            const auto toFloat = [&](std::uint32_t value) {
                if (!isFloat)
                {
                    return static_cast<float>(value) / (bits == 8 ? 255.0f : 65535.0f);
                }
                return bits == 16 ? HalfFloat::ToFloat(static_cast<std::uint16_t>(value))
                                  : std::bit_cast<float>(value);
            };
            for (std::size_t x = 0; x < blockWidth && x0 + x < width; ++x)
            {
                const std::uint32_t* pixel = values.data() + x * samples;
                float* target = image.rgba.data() + ((y0 + row) * width + x0 + x) * 4;
                if (photometric == 3)
                {
                    for (std::size_t c = 0; c < 3; ++c)
                    {
                        // The high byte, as libtiff: writers scale 8 bit palettes by 256 or by 257.
                        target[c] = static_cast<float>((*colorMap)[c * 256 + pixel[0]] >> 8) / 255.0f;
                    }
                    target[3] = 1.0f;
                    continue;
                }
                const float alpha = hasAlpha ? toFloat(pixel[colorSamples]) : 1.0f;
                for (std::size_t c = 0; c < 3; ++c)
                {
                    float value = toFloat(pixel[colorSamples == 3 ? c : 0]);
                    if (photometric == 0)
                    {
                        value = 1.0f - value;
                    }
                    if (associated && alpha > 0.0f)
                    {
                        value = isFloat ? value / alpha : std::min(value / alpha, 1.0f);
                    }
                    target[c] = value;
                }
                target[3] = alpha;
            }
        }
    }
    return image;
}

} // namespace reality::cooker
