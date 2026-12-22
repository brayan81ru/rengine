#pragma once

#include <RealityCore/Formats/DdsPixelFormat.h>

#include <cstddef>
#include <cstdint>
#include <type_traits>

namespace reality::core
{

// DDS_HEADER. docs/formats/dds.md has the values that the cooker writes for each kind of texture.
// Source: https://learn.microsoft.com/en-us/windows/win32/direct3ddds/dds-header
struct DdsHeader
{
    // m_flags: DDSD_*.
    static constexpr std::uint32_t kFlagCaps = 0x1;
    static constexpr std::uint32_t kFlagHeight = 0x2;
    static constexpr std::uint32_t kFlagWidth = 0x4;
    static constexpr std::uint32_t kFlagPitch = 0x8;
    static constexpr std::uint32_t kFlagPixelFormat = 0x1000;
    static constexpr std::uint32_t kFlagMipCount = 0x20000;
    static constexpr std::uint32_t kFlagLinearSize = 0x80000;
    static constexpr std::uint32_t kFlagDepth = 0x800000;

    // m_caps: DDSCAPS_*.
    static constexpr std::uint32_t kCapsComplex = 0x8;
    static constexpr std::uint32_t kCapsTexture = 0x1000;
    static constexpr std::uint32_t kCapsMipMap = 0x400000;

    // m_caps2: DDSCAPS2_*.
    static constexpr std::uint32_t kCaps2CubeAllFaces = 0xFE00; // DDSCAPS2_CUBEMAP and its six faces.
    static constexpr std::uint32_t kCaps2Volume = 0x200000;

    std::uint32_t m_size = 124;
    std::uint32_t m_flags = kFlagCaps | kFlagHeight | kFlagWidth | kFlagPixelFormat;
    std::uint32_t m_height = 0;
    std::uint32_t m_width = 0;
    std::uint32_t m_pitchOrLinearSize = 0; // Of the top mip. Readers compute it instead of trusting it.
    std::uint32_t m_depth = 0; // Only in 3D textures.
    std::uint32_t m_mipCount = 1;
    std::uint32_t m_reserved1[11] = {};
    DdsPixelFormat m_pixelFormat;
    std::uint32_t m_caps = kCapsTexture;
    std::uint32_t m_caps2 = 0;
    std::uint32_t m_caps3 = 0;
    std::uint32_t m_caps4 = 0;
    std::uint32_t m_reserved2 = 0;
};

static_assert(sizeof(DdsHeader) == 124);
static_assert(alignof(DdsHeader) == 4);
static_assert(offsetof(DdsHeader, m_mipCount) == 24);
static_assert(offsetof(DdsHeader, m_pixelFormat) == 72);
static_assert(offsetof(DdsHeader, m_caps) == 104);
static_assert(std::is_trivially_copyable_v<DdsHeader> && std::is_standard_layout_v<DdsHeader>);

} // namespace reality::core
