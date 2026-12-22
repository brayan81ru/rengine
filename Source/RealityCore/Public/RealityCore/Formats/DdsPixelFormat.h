#pragma once

#include <cstddef>
#include <cstdint>
#include <type_traits>

namespace reality::core
{

// DDS_PIXELFORMAT. The defaults are the only values that the engine writes and accepts: they say that
// the format is in DdsHeaderDxt10.
// Source: https://learn.microsoft.com/en-us/windows/win32/direct3ddds/dds-pixelformat
struct DdsPixelFormat
{
    static constexpr std::uint32_t kFlagFourCc = 0x4; // DDPF_FOURCC
    static constexpr std::uint32_t kFourCcDx10 = 0x30315844; // "DX10"

    std::uint32_t m_size = 32;
    std::uint32_t m_flags = kFlagFourCc;
    std::uint32_t m_fourCc = kFourCcDx10;
    std::uint32_t m_rgbBitCount = 0;
    std::uint32_t m_redMask = 0;
    std::uint32_t m_greenMask = 0;
    std::uint32_t m_blueMask = 0;
    std::uint32_t m_alphaMask = 0;
};

static_assert(sizeof(DdsPixelFormat) == 32);
static_assert(alignof(DdsPixelFormat) == 4);
static_assert(offsetof(DdsPixelFormat, m_fourCc) == 8);
static_assert(std::is_trivially_copyable_v<DdsPixelFormat> && std::is_standard_layout_v<DdsPixelFormat>);

} // namespace reality::core
