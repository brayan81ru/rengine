#include "TestImages.h"

#include <OpenEXR/ImfRgbaFile.h>

#include <libdeflate.h>

#if defined(_MSC_VER)
#pragma warning(push, 0)
#elif defined(__GNUC__)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wshadow"
#endif
#define STB_IMAGE_WRITE_IMPLEMENTATION
#define STB_IMAGE_WRITE_STATIC
#define STBI_WRITE_NO_STDIO
#include <stb_image_write.h>
#if defined(_MSC_VER)
#pragma warning(pop)
#elif defined(__GNUC__)
#pragma GCC diagnostic pop
#endif

#include <algorithm>
#include <array>
#include <bit>
#include <cstdlib>
#include <cstring>

namespace
{

using Bytes = std::vector<std::byte>;

void Put(Bytes& out, std::uint32_t value)
{
    out.push_back(static_cast<std::byte>(value & 0xFF));
}

void Put(Bytes& out, std::initializer_list<int> values)
{
    for (const int value : values)
    {
        Put(out, static_cast<std::uint32_t>(value));
    }
}

void PutInt(Bytes& out, std::uint32_t value, int size, bool bigEndian)
{
    for (int i = 0; i < size; ++i)
    {
        Put(out, value >> (8 * (bigEndian ? size - 1 - i : i)));
    }
}

// Codes of a JPEG or of LZW, from the high bit.
class BitStream
{
public:
    BitStream(Bytes& out, bool stuffing) : m_out(out), m_stuffing(stuffing) {}

    void Write(std::uint32_t value, int count)
    {
        for (int i = count - 1; i >= 0; --i)
        {
            m_current = (m_current << 1) | ((value >> i) & 1u);
            if (++m_count == 8)
            {
                Flush();
            }
        }
    }

    void Finish(std::uint32_t padding)
    {
        while (m_count != 0)
        {
            Write(padding, 1);
        }
    }

private:
    void Flush()
    {
        Put(m_out, m_current);
        if (m_stuffing && m_current == 0xFF)
        {
            Put(m_out, 0u);
        }
        m_current = 0;
        m_count = 0;
    }

    Bytes& m_out;
    bool m_stuffing;
    std::uint32_t m_current = 0;
    int m_count = 0;
};

// Only literal codes, with a clear before the table would force wider ones: valid and simple. The
// width follows what a decoder does: it adds one entry per code after the first.
Bytes Lzw(const Bytes& data)
{
    Bytes out;
    BitStream bits(out, false);
    std::size_t i = 0;
    do
    {
        bits.Write(256, 9);
        int width = 9;
        int next = 258;
        for (int n = 0; n < 600 && i < data.size(); ++n, ++i)
        {
            bits.Write(std::to_integer<std::uint32_t>(data[i]), width);
            if (n > 0 && ++next + 1 >= (1 << width) && width < 12)
            {
                ++width;
            }
        }
        if (i == data.size())
        {
            bits.Write(257, width);
        }
        else
        {
            bits.Write(256, width);
        }
    } while (i < data.size());
    bits.Finish(0);
    return out;
}

Bytes Compress(const Bytes& data, std::uint16_t compression)
{
    if (compression == 5)
    {
        return Lzw(data);
    }
    if (compression == 8)
    {
        libdeflate_compressor* compressor = libdeflate_alloc_compressor(6);
        Bytes out(libdeflate_zlib_compress_bound(compressor, data.size()));
        out.resize(libdeflate_zlib_compress(compressor, data.data(), data.size(), out.data(), out.size()));
        libdeflate_free_compressor(compressor);
        return out;
    }
    if (compression == 32773)
    {
        Bytes out;
        for (std::size_t i = 0; i < data.size(); i += 128)
        {
            const std::size_t count = std::min<std::size_t>(128, data.size() - i);
            Put(out, static_cast<std::uint32_t>(count - 1));
            out.insert(out.end(), data.begin() + static_cast<std::ptrdiff_t>(i),
                       data.begin() + static_cast<std::ptrdiff_t>(i + count));
        }
        return out;
    }
    return data;
}

void AppendWrite(void* context, void* data, int size)
{
    auto& out = *static_cast<Bytes*>(context);
    const auto* bytes = static_cast<const std::byte*>(data);
    out.insert(out.end(), bytes, bytes + size);
}

class MemoryOutput final : public OPENEXR_IMF_NAMESPACE::OStream
{
public:
    MemoryOutput() : OStream("memory") {}

    void write(const char c[], int n) override
    {
        const auto count = static_cast<std::size_t>(n);
        if (m_position + count > data.size())
        {
            data.resize(m_position + count);
        }
        std::memcpy(data.data() + m_position, c, count);
        m_position += count;
    }

    std::uint64_t tellp() override { return m_position; }
    void seekp(std::uint64_t position) override { m_position = static_cast<std::size_t>(position); }

    Bytes data;

private:
    std::size_t m_position = 0;
};

} // namespace

std::vector<std::uint8_t> TestImages::Gradient(int width, int height, bool transparent)
{
    std::vector<std::uint8_t> pixels;
    for (int y = 0; y < height; ++y)
    {
        for (int x = 0; x < width; ++x)
        {
            pixels.push_back(static_cast<std::uint8_t>(std::min(20 + x * 2, 250)));
            pixels.push_back(static_cast<std::uint8_t>(std::min(30 + y * 2, 250)));
            pixels.push_back(static_cast<std::uint8_t>(std::min(60 + x + y, 250)));
            pixels.push_back(transparent ? static_cast<std::uint8_t>(x * 255 / std::max(width - 1, 1)) : 255);
        }
    }
    return pixels;
}

std::vector<std::byte> TestImages::Png(const std::vector<std::uint8_t>& pixels, int width, int height, int channels)
{
    Bytes out;
    stbi_write_png_to_func(&AppendWrite, &out, width, height, channels, pixels.data(), width * channels);
    return out;
}

std::vector<std::byte> TestImages::Jpeg(const std::vector<std::uint8_t>& blockColors, int blocksX, int blocksY)
{
    Bytes out;
    Put(out, {0xFF, 0xD8});
    Put(out, {0xFF, 0xDB, 0, 67, 0}); // One quantization table of ones.
    for (int i = 0; i < 64; ++i)
    {
        Put(out, {1});
    }
    const int width = blocksX * 8;
    const int height = blocksY * 8;
    Put(out, {0xFF, 0xC0, 0, 17, 8, height >> 8, height, width >> 8, width, 3, 1, 0x11, 0, 2, 0x11, 0, 3, 0x11, 0});
    // DC: the categories 0 to 11 with 4 bit codes. AC: only the end of block, with the code 0.
    Put(out, {0xFF, 0xC4, 0, 31, 0x00, 0, 0, 0, 12, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0});
    Put(out, {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11});
    Put(out, {0xFF, 0xC4, 0, 20, 0x10, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0}); // The last is the symbol.
    Put(out, {0xFF, 0xDA, 0, 12, 3, 1, 0, 2, 0, 3, 0, 0, 63, 0});
    BitStream bits(out, true);
    std::array<int, 3> previous{};
    for (int block = 0; block < blocksX * blocksY; ++block)
    {
        for (std::size_t c = 0; c < 3; ++c)
        {
            // The DC of a flat block of value v is 8 (v - 128). The components are Y, Cb and Cr.
            const int dc = (blockColors[static_cast<std::size_t>(block) * 3 + c] - 128) * 8;
            const int difference = dc - previous[c];
            previous[c] = dc;
            const int category = std::bit_width(static_cast<unsigned int>(std::abs(difference)));
            bits.Write(static_cast<std::uint32_t>(category), 4);
            bits.Write(static_cast<std::uint32_t>(difference >= 0 ? difference : difference - 1), category);
            bits.Write(0, 1);
        }
    }
    bits.Finish(1);
    Put(out, {0xFF, 0xD9});
    return out;
}

std::vector<std::byte> TestImages::Tga(const std::vector<std::uint8_t>& pixels, int width, int height, int channels,
                                       bool runLength)
{
    Bytes out;
    Put(out, {0, 0, (channels == 1 ? 3 : 2) + (runLength ? 8 : 0), 0, 0, 0, 0, 0, 0, 0, 0, 0});
    PutInt(out, static_cast<std::uint32_t>(width), 2, false);
    PutInt(out, static_cast<std::uint32_t>(height), 2, false);
    Put(out, {channels * 8, channels == 4 ? 8 : 0});
    for (int y = height - 1; y >= 0; --y)
    {
        for (int x = 0; x < width; ++x)
        {
            const std::uint8_t* p = pixels.data() + (y * width + x) * 4;
            if (runLength)
            {
                Put(out, {0x80}); // A run of one pixel.
            }
            if (channels == 1)
            {
                Put(out, {p[0]});
                continue;
            }
            Put(out, {p[2], p[1], p[0]});
            if (channels == 4)
            {
                Put(out, {p[3]});
            }
        }
    }
    return out;
}

std::vector<std::byte> TestImages::Tiff(const std::vector<std::uint8_t>& pixels, int width, int height,
                                        const TiffOptions& options)
{
    const bool big = options.bigEndian;
    const int sample = options.bits / 8;
    const bool tiled = options.tileSize != 0;
    const int blockWidth = tiled ? options.tileSize : width;
    const int blockHeight = tiled ? options.tileSize : 5;

    Bytes out;
    Put(out, {big ? 'M' : 'I', big ? 'M' : 'I'});
    PutInt(out, 42, 2, big);
    PutInt(out, 0, 4, big); // Offset of the directory, written at the end.

    std::vector<std::uint32_t> offsets;
    std::vector<std::uint32_t> sizes;
    for (int y0 = 0; y0 < height; y0 += blockHeight)
    {
        for (int x0 = 0; x0 < width; x0 += blockWidth)
        {
            const int rows = tiled ? blockHeight : std::min(blockHeight, height - y0);
            Bytes block;
            for (int y = 0; y < rows; ++y)
            {
                std::vector<std::uint32_t> row;
                for (int x = 0; x < blockWidth; ++x)
                {
                    const std::uint8_t* p = pixels.data() + (std::min(y0 + y, height - 1) * width +
                                                             std::min(x0 + x, width - 1)) * 4;
                    for (int c = 0; c < options.channels; ++c)
                    {
                        const std::uint32_t value = p[c];
                        row.push_back(options.bits == 8    ? value
                                      : options.bits == 16 ? value * 257
                                                           : std::bit_cast<std::uint32_t>(
                                                                 static_cast<float>(value) / 64.0f));
                    }
                }
                for (std::size_t i = row.size(); options.predictor && i-- > static_cast<std::size_t>(options.channels);)
                {
                    row[i] -= row[i - static_cast<std::size_t>(options.channels)];
                }
                for (const std::uint32_t value : row)
                {
                    PutInt(block, value, sample, big);
                }
            }
            const Bytes compressed = Compress(block, options.compression);
            offsets.push_back(static_cast<std::uint32_t>(out.size()));
            sizes.push_back(static_cast<std::uint32_t>(compressed.size()));
            out.insert(out.end(), compressed.begin(), compressed.end());
        }
    }

    struct Tag
    {
        std::uint16_t id;
        std::vector<std::uint32_t> values;
    };
    const auto u = [](int value) { return static_cast<std::uint32_t>(value); };
    std::vector<Tag> tags = {
        {256, {u(width)}},
        {257, {u(height)}},
        {258, std::vector<std::uint32_t>(static_cast<std::size_t>(options.channels), u(options.bits))},
        {259, {options.compression}},
        {262, {options.channels == 1 ? 1u : 2u}},
        {277, {u(options.channels)}},
        {317, {options.predictor ? 2u : 1u}},
        {339, {options.bits == 32 ? 3u : 1u}},
    };
    if (tiled)
    {
        tags.push_back({322, {u(blockWidth)}});
        tags.push_back({323, {u(blockHeight)}});
        tags.push_back({324, offsets});
        tags.push_back({325, sizes});
    }
    else
    {
        tags.push_back({273, offsets});
        tags.push_back({278, {u(blockHeight)}});
        tags.push_back({279, sizes});
    }
    if (options.channels == 4)
    {
        tags.push_back({338, {2u}}); // Unassociated alpha.
    }
    std::sort(tags.begin(), tags.end(), [](const Tag& a, const Tag& b) { return a.id < b.id; });

    // The arrays that do not fit in their entry go before the directory.
    std::vector<std::uint32_t> arrays;
    for (const Tag& tag : tags)
    {
        arrays.push_back(static_cast<std::uint32_t>(out.size()));
        for (std::size_t i = 0; tag.values.size() > 1 && i < tag.values.size(); ++i)
        {
            PutInt(out, tag.values[i], 4, big);
        }
    }
    Bytes offset;
    PutInt(offset, static_cast<std::uint32_t>(out.size()), 4, big);
    std::copy(offset.begin(), offset.end(), out.begin() + 4);
    PutInt(out, static_cast<std::uint32_t>(tags.size()), 2, big);
    for (std::size_t i = 0; i < tags.size(); ++i)
    {
        PutInt(out, tags[i].id, 2, big);
        PutInt(out, 4, 2, big); // LONG
        PutInt(out, static_cast<std::uint32_t>(tags[i].values.size()), 4, big);
        PutInt(out, tags[i].values.size() > 1 ? arrays[i] : tags[i].values[0], 4, big);
    }
    PutInt(out, 0, 4, big);
    return out;
}

std::vector<std::byte> TestImages::Hdr(const std::vector<std::uint8_t>& texels, int width, int height, bool runLength)
{
    const std::string header = "#?RADIANCE\nFORMAT=32-bit_rle_rgbe\n\n-Y " + std::to_string(height) + " +X " +
                               std::to_string(width) + "\n";
    Bytes out;
    for (const char c : header)
    {
        Put(out, {c});
    }
    for (int y = 0; y < height; ++y)
    {
        const std::uint8_t* row = texels.data() + y * width * 4;
        if (!runLength)
        {
            for (int i = 0; i < width * 4; ++i)
            {
                Put(out, {row[i]});
            }
            continue;
        }
        Put(out, {2, 2, width >> 8, width & 0xFF});
        for (int c = 0; c < 4; ++c)
        {
            // Half the row as a literal and half as runs of one.
            const int literal = std::min(width / 2, 128);
            Put(out, {literal});
            for (int x = 0; x < literal; ++x)
            {
                Put(out, {row[x * 4 + c]});
            }
            for (int x = literal; x < width; ++x)
            {
                Put(out, {129, row[x * 4 + c]});
            }
        }
    }
    return out;
}

std::vector<std::byte> TestImages::Exr(const std::vector<float>& rgba, int width, int height)
{
    namespace exr = OPENEXR_IMF_NAMESPACE;
    std::vector<exr::Rgba> pixels;
    for (std::size_t i = 0; i < rgba.size(); i += 4)
    {
        pixels.emplace_back(rgba[i], rgba[i + 1], rgba[i + 2], rgba[i + 3]);
    }
    MemoryOutput stream;
    {
        exr::RgbaOutputFile file(stream, exr::Header(width, height), exr::WRITE_RGBA, 0);
        file.setFrameBuffer(pixels.data(), 1, static_cast<std::size_t>(width));
        file.writePixels(height);
    }
    return stream.data;
}
