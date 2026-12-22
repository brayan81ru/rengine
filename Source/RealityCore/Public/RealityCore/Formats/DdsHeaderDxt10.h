#pragma once

#include <RealityCore/Formats/DxgiFormat.h>

#include <cstddef>
#include <cstdint>
#include <type_traits>

namespace reality::core
{

// DDS_HEADER_DXT10. Mandatory in the .dds files of the engine.
// Source: https://learn.microsoft.com/en-us/windows/win32/direct3ddds/dds-header-dxt10
struct DdsHeaderDxt10
{
    // m_resourceDimension. 1D textures are not supported.
    static constexpr std::uint32_t kDimensionTexture2D = 3;
    static constexpr std::uint32_t kDimensionTexture3D = 4;

    static constexpr std::uint32_t kMiscTextureCube = 0x4; // m_miscFlag

    // m_miscFlags2: the alpha mode, in its 3 lower bits. The rest are zero.
    static constexpr std::uint32_t kAlphaModeUnknown = 0;
    static constexpr std::uint32_t kAlphaModeStraight = 1;
    static constexpr std::uint32_t kAlphaModePremultiplied = 2;
    static constexpr std::uint32_t kAlphaModeOpaque = 3;
    static constexpr std::uint32_t kAlphaModeCustom = 4; // A channel of data.

    DxgiFormat m_format = DxgiFormat::Unknown; // Validate it before using it as an enum.
    std::uint32_t m_resourceDimension = kDimensionTexture2D;
    std::uint32_t m_miscFlag = 0;
    std::uint32_t m_arraySize = 1; // Of cubes, not of faces, if it is a cube. 1 if it is 3D.
    std::uint32_t m_miscFlags2 = kAlphaModeUnknown;
};

static_assert(sizeof(DdsHeaderDxt10) == 20);
static_assert(alignof(DdsHeaderDxt10) == 4);
static_assert(offsetof(DdsHeaderDxt10, m_arraySize) == 12);
static_assert(std::is_trivially_copyable_v<DdsHeaderDxt10> && std::is_standard_layout_v<DdsHeaderDxt10>);

} // namespace reality::core
