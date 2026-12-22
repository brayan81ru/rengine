#pragma once

#include <RealityCore/Formats/DxgiFormat.h>

#include <cstdint>

namespace reality::core
{

// Sizes of a pixel format, to compute those of a .dds. A format that is not compressed has blocks of one texel.
struct DxgiFormatInfo
{
    std::uint32_t m_blockExtent = 0; // Width and height of a block, in texels: 1 or 4.
    std::uint32_t m_blockBytes = 0; // Zero: not a value of DxgiFormat, or Unknown.

    // format may be any value read from a file.
    static DxgiFormatInfo Get(DxgiFormat format) noexcept;
};

} // namespace reality::core
