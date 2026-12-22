#include <Texture/TextureCompressor.h>

#include <Texture/Bc1Encoder.h>
#include <Texture/Bc4Encoder.h>
#include <Texture/Bc6hEncoder.h>
#include <Texture/Bc7Encoder.h>
#include <Texture/BlockBits.h>
#include <Texture/BlockTexels.h>

#include <algorithm>

namespace reality::cooker
{

namespace
{

using core::DxgiFormat;

std::size_t BlockSize(DxgiFormat format) noexcept
{
    switch (format)
    {
    case DxgiFormat::Bc1Unorm:
    case DxgiFormat::Bc1UnormSrgb:
    case DxgiFormat::Bc4Unorm:
        return 8;
    default:
        return 16;
    }
}

void EncodeBlock(const BlockTexels& texels, DxgiFormat format, std::uint32_t refinePasses, std::byte* block) noexcept
{
    switch (format)
    {
    case DxgiFormat::Bc1Unorm:
    case DxgiFormat::Bc1UnormSrgb:
        // Punch-through alpha only for color: in data it would blacken texels.
        Bc1Encoder::Encode(texels, format == DxgiFormat::Bc1UnormSrgb, refinePasses, block);
        break;
    case DxgiFormat::Bc2Unorm:
    case DxgiFormat::Bc2UnormSrgb:
    {
        BlockBits alpha(block);
        for (const auto& texel : texels)
        {
            alpha.Write(static_cast<std::uint32_t>((texel[3] * 15 + 127) / 255), 4);
        }
        Bc1Encoder::Encode(texels, false, refinePasses, block + 8);
        break;
    }
    case DxgiFormat::Bc3Unorm:
    case DxgiFormat::Bc3UnormSrgb:
        Bc4Encoder::Encode(texels, 3, block);
        Bc1Encoder::Encode(texels, false, refinePasses, block + 8);
        break;
    case DxgiFormat::Bc4Unorm:
        Bc4Encoder::Encode(texels, 0, block);
        break;
    case DxgiFormat::Bc5Unorm:
        Bc4Encoder::Encode(texels, 0, block);
        Bc4Encoder::Encode(texels, 1, block + 8);
        break;
    case DxgiFormat::Bc6hUf16:
        Bc6hEncoder::Encode(texels, refinePasses, block);
        break;
    default:
        Bc7Encoder::Encode(texels, refinePasses, block);
        break;
    }
}

struct BlockRows
{
    const TexelLevel* level;
    DxgiFormat format;
    std::uint32_t refinePasses;
    std::byte* out;

    void Encode(std::uint32_t first, std::uint32_t end) const noexcept
    {
        const std::uint32_t across = (level->width + 3) / 4;
        const std::size_t blockSize = BlockSize(format);
        for (std::uint32_t by = first; by < end; ++by)
        {
            for (std::uint32_t bx = 0; bx < across; ++bx)
            {
                BlockTexels texels{};
                for (std::uint32_t i = 0; i < 16; ++i)
                {
                    // Texels past the edge repeat the last one.
                    const std::uint32_t x = std::min(bx * 4 + i % 4, level->width - 1);
                    const std::uint32_t y = std::min(by * 4 + i / 4, level->height - 1);
                    texels[i] = level->texels[std::size_t{y} * level->width + x];
                }
                EncodeBlock(texels, format, refinePasses, out + (std::size_t{by} * across + bx) * blockSize);
            }
        }
    }
};

// Rows of blocks per task: enough work to be worth the queue.
constexpr std::uint32_t kRowsPerTask = 4;

} // namespace

void TextureCompressor::Compress(const TexelLevel& level, DxgiFormat format, std::uint32_t refinePasses,
                                 core::ThreadPool& pool, std::vector<std::byte>& out)
{
    const std::size_t offset = out.size();
    if (format == DxgiFormat::R8G8B8A8Unorm || format == DxgiFormat::R8G8B8A8UnormSrgb ||
        format == DxgiFormat::R16G16B16A16Float)
    {
        const bool wide = format == DxgiFormat::R16G16B16A16Float;
        out.reserve(offset + level.texels.size() * (wide ? 8 : 4));
        for (const auto& texel : level.texels)
        {
            for (const std::int32_t value : texel)
            {
                out.push_back(static_cast<std::byte>(value & 0xFF));
                if (wide)
                {
                    out.push_back(static_cast<std::byte>((value >> 8) & 0xFF));
                }
            }
        }
        return;
    }

    const std::uint32_t rows = (level.height + 3) / 4;
    out.resize(offset + std::size_t{(level.width + 3) / 4} * rows * BlockSize(format)); // Zeroed.
    const BlockRows work{&level, format, refinePasses, out.data() + offset};
    std::vector<core::TaskHandle> tasks;
    for (std::uint32_t first = 0; first < rows; first += kRowsPerTask)
    {
        const std::uint32_t end = std::min(first + kRowsPerTask, rows);
        tasks.push_back(pool.Submit([&work, first, end]() noexcept { work.Encode(first, end); }));
    }
    for (const core::TaskHandle task : tasks)
    {
        pool.Wait(task);
    }
}

} // namespace reality::cooker
