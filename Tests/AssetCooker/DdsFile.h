#pragma once

#include <RealityCore/Formats/DdsFileHeader.h>

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

// Test-side reader of a .dds of the engine. It applies the checks of docs/formats/dds.md, and those
// of the fields that the cooker writes, without using its code.
class DdsFile
{
public:
    explicit DdsFile(std::vector<std::byte> bytes);

    // Empty means that the file passed every check.
    const std::string& GetError() const { return m_error; }

    reality::core::DxgiFormat GetFormat() const { return m_header.m_headerDxt10.m_format; }
    std::uint32_t GetWidth(std::uint32_t mip = 0) const;
    std::uint32_t GetHeight(std::uint32_t mip = 0) const;
    std::uint32_t GetMipCount() const { return m_header.m_header.m_mipCount; }
    std::uint32_t GetAlphaMode() const { return m_header.m_headerDxt10.m_miscFlags2; }

    // RGBA of each texel of a mip: 8 bit values, or the bits of half floats for BC6H and RGBA16F.
    std::vector<std::int32_t> Decode(std::uint32_t mip = 0) const;

private:
    std::size_t GetMipSize(std::uint32_t mip) const;

    std::vector<std::byte> m_bytes;
    reality::core::DdsFileHeader m_header;
    std::string m_error;
};
