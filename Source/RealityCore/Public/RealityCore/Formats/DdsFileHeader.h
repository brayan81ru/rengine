#pragma once

#include <RealityCore/Formats/DdsHeader.h>
#include <RealityCore/Formats/DdsHeaderDxt10.h>
#include <RealityCore/Serialization/BinaryScalar.h> // Asserts that the platform is little-endian.

#include <cstddef>
#include <cstdint>
#include <type_traits>

namespace reality::core
{

// First bytes of a texture. The engine uses standard .dds files, always with the DX10 extension; the
// cooker converts any other variant.
//
// The texels follow, without padding, up to the end of the file:
//   for each array element, for each face (+X -X +Y -Y +Z -Z), for each mip from the largest, for each
//   depth slice: the rows of blocks or texels, from the top.
//
// A .dds has neither version nor hash: ManifestEntry::m_contentHash protects it. The data is untrusted;
// docs/formats/dds.md lists the checks of a reader.
// Source: https://learn.microsoft.com/en-us/windows/win32/direct3ddds/dx-graphics-dds-pguide
struct DdsFileHeader
{
    static constexpr std::uint32_t kMagic = 0x20534444; // "DDS "

    // Limits of the format, to bound the sizes that a reader computes. Those of the device may be lower.
    static constexpr std::uint32_t kMaxDimension2D = 16384;
    static constexpr std::uint32_t kMaxDimension3D = 2048;
    static constexpr std::uint32_t kMaxArrayLayers = 2048; // Each face of a cube is one.

    std::uint32_t m_magic = kMagic;
    DdsHeader m_header;
    DdsHeaderDxt10 m_headerDxt10;
};

static_assert(sizeof(DdsFileHeader) == 148);
static_assert(alignof(DdsFileHeader) == 4);
static_assert(offsetof(DdsFileHeader, m_header) == 4);
static_assert(offsetof(DdsFileHeader, m_headerDxt10) == 128);
static_assert(std::is_trivially_copyable_v<DdsFileHeader> && std::is_standard_layout_v<DdsFileHeader>);

} // namespace reality::core
