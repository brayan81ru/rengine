#include "BlockDecoder.h"

#include <utility>

using reality::core::DxgiFormat;

namespace
{

class Reader
{
public:
    explicit Reader(const std::uint8_t* data) : m_data(data) {}

    std::int32_t Read(int count)
    {
        std::int32_t value = 0;
        for (int i = 0; i < count; ++i, ++m_position)
        {
            value |= ((m_data[m_position / 8] >> (m_position % 8)) & 1) << i;
        }
        return value;
    }

private:
    const std::uint8_t* m_data;
    int m_position = 0;
};

void Color(const std::uint8_t* block, bool fourColorsAlways, BlockDecoder::Texels& out)
{
    Reader reader(block);
    const std::int32_t c0 = reader.Read(16);
    const std::int32_t c1 = reader.Read(16);
    std::int32_t palette[4][4] = {};
    for (int e = 0; e < 2; ++e)
    {
        const std::int32_t c = e == 0 ? c0 : c1;
        const std::int32_t r = c >> 11;
        const std::int32_t g = (c >> 5) & 63;
        const std::int32_t b = c & 31;
        palette[e][0] = r << 3 | r >> 2;
        palette[e][1] = g << 2 | g >> 4;
        palette[e][2] = b << 3 | b >> 2;
        palette[e][3] = 255;
    }
    const bool four = fourColorsAlways || c0 > c1;
    for (int c = 0; c < 3; ++c)
    {
        palette[2][c] = four ? (2 * palette[0][c] + palette[1][c] + 1) / 3 : (palette[0][c] + palette[1][c] + 1) / 2;
        palette[3][c] = four ? (palette[0][c] + 2 * palette[1][c] + 1) / 3 : 0;
    }
    palette[2][3] = 255;
    palette[3][3] = four ? 255 : 0;
    for (auto& texel : out)
    {
        const std::int32_t index = reader.Read(2);
        for (int c = 0; c < 4; ++c)
        {
            texel[static_cast<std::size_t>(c)] = palette[index][c];
        }
    }
}

void Channel(const std::uint8_t* block, std::size_t channel, BlockDecoder::Texels& out)
{
    Reader reader(block);
    std::int32_t palette[8] = {};
    palette[0] = reader.Read(8);
    palette[1] = reader.Read(8);
    const bool eight = palette[0] > palette[1];
    const int steps = eight ? 7 : 5;
    for (int i = 1; i < steps; ++i)
    {
        palette[i + 1] = ((steps - i) * palette[0] + i * palette[1] + steps / 2) / steps;
    }
    if (!eight)
    {
        palette[6] = 0;
        palette[7] = 255;
    }
    for (auto& texel : out)
    {
        texel[channel] = palette[reader.Read(3)];
    }
}

constexpr int kWeights2[] = {0, 21, 43, 64};
constexpr int kWeights4[] = {0, 4, 9, 13, 17, 21, 26, 30, 34, 38, 43, 47, 51, 55, 60, 64};

std::int32_t Mix(std::int32_t a, std::int32_t b, int weight)
{
    return ((64 - weight) * a + weight * b + 32) >> 6;
}

bool Bc7(const std::uint8_t* block, BlockDecoder::Texels& out)
{
    Reader reader(block);
    int mode = 0;
    while (mode < 8 && reader.Read(1) == 0)
    {
        ++mode;
    }
    std::int32_t end[2][4] = {};
    if (mode == 6)
    {
        for (int c = 0; c < 4; ++c)
        {
            end[0][c] = reader.Read(7);
            end[1][c] = reader.Read(7);
        }
        for (auto& endpoint : end)
        {
            const std::int32_t parity = reader.Read(1);
            for (std::int32_t& value : endpoint)
            {
                value = value << 1 | parity;
            }
        }
        for (std::size_t i = 0; i < 16; ++i)
        {
            const int weight = kWeights4[reader.Read(i == 0 ? 3 : 4)];
            for (std::size_t c = 0; c < 4; ++c)
            {
                out[i][c] = Mix(end[0][c], end[1][c], weight);
            }
        }
        return true;
    }
    if (mode == 5)
    {
        const std::int32_t rotation = reader.Read(2);
        for (int c = 0; c < 3; ++c)
        {
            for (auto& endpoint : end)
            {
                const std::int32_t value = reader.Read(7);
                endpoint[c] = value << 1 | value >> 6;
            }
        }
        end[0][3] = reader.Read(8);
        end[1][3] = reader.Read(8);
        for (std::size_t i = 0; i < 16; ++i)
        {
            const int weight = kWeights2[reader.Read(i == 0 ? 1 : 2)];
            for (std::size_t c = 0; c < 3; ++c)
            {
                out[i][c] = Mix(end[0][c], end[1][c], weight);
            }
        }
        for (std::size_t i = 0; i < 16; ++i)
        {
            out[i][3] = Mix(end[0][3], end[1][3], kWeights2[reader.Read(i == 0 ? 1 : 2)]);
            if (rotation != 0)
            {
                std::swap(out[i][3], out[i][static_cast<std::size_t>(rotation - 1)]);
            }
        }
        return true;
    }
    return false;
}

bool Bc6h(const std::uint8_t* block, BlockDecoder::Texels& out)
{
    Reader reader(block);
    if (reader.Read(5) != 3)
    {
        return false;
    }
    std::int32_t end[2][3] = {};
    for (auto& endpoint : end)
    {
        for (std::int32_t& value : endpoint)
        {
            const std::int32_t code = reader.Read(10);
            value = code == 0 ? 0 : code == 1023 ? 0xFFFF : ((code << 16) + 0x8000) >> 10;
        }
    }
    for (std::size_t i = 0; i < 16; ++i)
    {
        const int weight = kWeights4[reader.Read(i == 0 ? 3 : 4)];
        for (std::size_t c = 0; c < 3; ++c)
        {
            out[i][c] = (Mix(end[0][c], end[1][c], weight) * 31) >> 6;
        }
        out[i][3] = 0x3C00;
    }
    return true;
}

} // namespace

BlockDecoder::Texels BlockDecoder::Decode(const std::uint8_t* block, DxgiFormat format)
{
    Texels out{};
    for (auto& texel : out)
    {
        texel = {0, 0, 0, 255};
    }
    bool known = true;
    switch (format)
    {
    case DxgiFormat::Bc1Unorm:
    case DxgiFormat::Bc1UnormSrgb:
        Color(block, false, out);
        break;
    case DxgiFormat::Bc2Unorm:
    case DxgiFormat::Bc2UnormSrgb:
    {
        Color(block + 8, true, out);
        Reader alpha(block);
        for (auto& texel : out)
        {
            texel[3] = alpha.Read(4) * 17;
        }
        break;
    }
    case DxgiFormat::Bc3Unorm:
    case DxgiFormat::Bc3UnormSrgb:
        Color(block + 8, true, out);
        Channel(block, 3, out);
        break;
    case DxgiFormat::Bc4Unorm:
        Channel(block, 0, out);
        break;
    case DxgiFormat::Bc5Unorm:
        Channel(block, 0, out);
        Channel(block + 8, 1, out);
        break;
    case DxgiFormat::Bc6hUf16:
        known = Bc6h(block, out);
        break;
    default:
        known = Bc7(block, out);
        break;
    }
    if (!known)
    {
        for (auto& texel : out)
        {
            texel = {-1, -1, -1, -1};
        }
    }
    return out;
}
