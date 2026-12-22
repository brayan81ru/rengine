#pragma once

#include <RealityCore/Formats/AssetId.h>
#include <RealityCore/Formats/FileString.h>
#include <RealityCore/Formats/MaterialAddressMode.h>
#include <RealityCore/Formats/MaterialFilter.h>

#include <cstddef>
#include <cstdint>
#include <type_traits>

namespace reality::core
{

// A texture of the shader and how to sample it. See MaterialSection::Textures.
//
// Sorted by name, in byte order, without repeated names. Missing and unknown names are handled as in
// MaterialParameter. The color space is in the pixel format of the texture.
struct MaterialTexture
{
    AssetId m_texture; // A .dds. Not zero: a texture that is not set has no element.
    FileString m_name; // Not empty.
    // Validate these before using them as enums.
    MaterialAddressMode m_addressU = MaterialAddressMode::Repeat;
    MaterialAddressMode m_addressV = MaterialAddressMode::Repeat;
    MaterialFilter m_filter = MaterialFilter::Linear;
    std::uint8_t m_texCoordSet = 0; // 0 or 1.
    std::uint32_t m_reserved = 0;
};

static_assert(sizeof(MaterialTexture) == 24);
static_assert(alignof(MaterialTexture) == 8);
static_assert(offsetof(MaterialTexture, m_name) == 8);
static_assert(offsetof(MaterialTexture, m_addressU) == 16);
static_assert(offsetof(MaterialTexture, m_texCoordSet) == 19);
static_assert(offsetof(MaterialTexture, m_reserved) == 20);
static_assert(std::is_trivially_copyable_v<MaterialTexture> && std::is_standard_layout_v<MaterialTexture>);
static_assert(std::has_unique_object_representations_v<MaterialTexture>);

} // namespace reality::core
