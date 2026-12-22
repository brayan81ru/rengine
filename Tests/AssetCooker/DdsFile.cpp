#include "DdsFile.h"

#include "BlockDecoder.h"

#include <algorithm>
#include <cstring>

using reality::core::DdsFileHeader;
using reality::core::DdsHeader;
using reality::core::DxgiFormat;

namespace
{

// Bytes per block of a compressed format, or per texel.
std::size_t UnitSize(DxgiFormat format, bool& compressed)
{
    compressed = true;
    switch (format)
    {
    case DxgiFormat::Bc1Unorm:
    case DxgiFormat::Bc1UnormSrgb:
    case DxgiFormat::Bc4Unorm:
        return 8;
    case DxgiFormat::Bc2Unorm:
    case DxgiFormat::Bc2UnormSrgb:
    case DxgiFormat::Bc3Unorm:
    case DxgiFormat::Bc3UnormSrgb:
    case DxgiFormat::Bc5Unorm:
    case DxgiFormat::Bc6hUf16:
    case DxgiFormat::Bc7Unorm:
    case DxgiFormat::Bc7UnormSrgb:
        return 16;
    case DxgiFormat::R8G8B8A8Unorm:
    case DxgiFormat::R8G8B8A8UnormSrgb:
        compressed = false;
        return 4;
    case DxgiFormat::R16G16B16A16Float:
        compressed = false;
        return 8;
    default:
        return 0;
    }
}

} // namespace

DdsFile::DdsFile(std::vector<std::byte> bytes) : m_bytes(std::move(bytes))
{
    if (m_bytes.size() < sizeof(DdsFileHeader))
    {
        m_error = "too small";
        return;
    }
    std::memcpy(&m_header, m_bytes.data(), sizeof(m_header));
    const DdsHeader& header = m_header.m_header;
    bool compressed = false;
    if (m_header.m_magic != DdsFileHeader::kMagic || header.m_size != 124 || header.m_pixelFormat.m_size != 32 ||
        header.m_pixelFormat.m_flags != 0x4 || header.m_pixelFormat.m_fourCc != 0x30315844)
    {
        m_error = "not a DX10 DDS";
        return;
    }
    if (UnitSize(GetFormat(), compressed) == 0 || m_header.m_headerDxt10.m_resourceDimension != 3 ||
        m_header.m_headerDxt10.m_arraySize != 1 || m_header.m_headerDxt10.m_miscFlag != 0)
    {
        m_error = "not a plain 2D texture of a known format";
        return;
    }
    std::uint32_t mips = 1;
    for (std::uint32_t side = std::max(header.m_width, header.m_height); side > 1; side /= 2)
    {
        ++mips;
    }
    if (header.m_width == 0 || header.m_height == 0 || header.m_width > 16384 || header.m_height > 16384 ||
        header.m_mipCount == 0 || header.m_mipCount > mips || header.m_depth != 0)
    {
        m_error = "bad dimensions";
        return;
    }
    std::size_t size = sizeof(DdsFileHeader);
    for (std::uint32_t mip = 0; mip < header.m_mipCount; ++mip)
    {
        size += GetMipSize(mip);
    }
    if (size != m_bytes.size())
    {
        m_error = "the size of the file is not that of its mips";
        return;
    }
    std::uint32_t flags = 0x1 | 0x2 | 0x4 | 0x1000 | (compressed ? 0x80000u : 0x8u);
    std::uint32_t caps = 0x1000;
    if (header.m_mipCount > 1)
    {
        flags |= 0x20000;
        caps |= 0x8 | 0x400000;
    }
    const std::size_t pitch = compressed ? GetMipSize(0) : GetMipSize(0) / header.m_height;
    if (header.m_flags != flags || header.m_caps != caps || header.m_caps2 != 0 || header.m_pitchOrLinearSize != pitch)
    {
        m_error = "the header fields are not those of docs/formats/dds.md";
    }
}

std::uint32_t DdsFile::GetWidth(std::uint32_t mip) const
{
    return std::max(m_header.m_header.m_width >> mip, 1u);
}

std::uint32_t DdsFile::GetHeight(std::uint32_t mip) const
{
    return std::max(m_header.m_header.m_height >> mip, 1u);
}

std::size_t DdsFile::GetMipSize(std::uint32_t mip) const
{
    bool compressed = false;
    const std::size_t unit = UnitSize(GetFormat(), compressed);
    const std::size_t width = compressed ? (GetWidth(mip) + 3) / 4 : GetWidth(mip);
    const std::size_t height = compressed ? (GetHeight(mip) + 3) / 4 : GetHeight(mip);
    return width * height * unit;
}

std::vector<std::int32_t> DdsFile::Decode(std::uint32_t mip) const
{
    std::size_t offset = sizeof(DdsFileHeader);
    for (std::uint32_t i = 0; i < mip; ++i)
    {
        offset += GetMipSize(i);
    }
    bool compressed = false;
    const std::size_t unit = UnitSize(GetFormat(), compressed);
    const std::uint32_t width = GetWidth(mip);
    const std::uint32_t height = GetHeight(mip);
    std::vector<std::int32_t> texels(std::size_t{width} * height * 4);
    const auto* data = reinterpret_cast<const std::uint8_t*>(m_bytes.data()) + offset;
    if (!compressed)
    {
        const bool wide = unit == 8;
        for (std::size_t i = 0; i < texels.size(); ++i)
        {
            texels[i] = wide ? data[i * 2] | data[i * 2 + 1] << 8 : data[i];
        }
        return texels;
    }
    for (std::uint32_t by = 0; by < (height + 3) / 4; ++by)
    {
        for (std::uint32_t bx = 0; bx < (width + 3) / 4; ++bx, data += unit)
        {
            const auto block = BlockDecoder::Decode(data, GetFormat());
            for (std::uint32_t i = 0; i < 16; ++i)
            {
                const std::uint32_t x = bx * 4 + i % 4;
                const std::uint32_t y = by * 4 + i / 4;
                if (x < width && y < height)
                {
                    std::copy(block[i].begin(), block[i].end(),
                              texels.begin() + static_cast<std::ptrdiff_t>((std::size_t{y} * width + x) * 4));
                }
            }
        }
    }
    return texels;
}
