#pragma once

#include <RealityCore/Formats/MaterialAddressMode.h>
#include <RealityCore/Formats/MaterialFilter.h>

#include <cstdint>
#include <string>

namespace reality::assetmeta
{

// A texture that a MaterialSource gives to its shader, with how it is sampled. An instance replaces all of it.
struct MaterialSourceTexture
{
    std::string m_name{}; // In the shader.
    std::string m_path{}; // Asset path of the .dds, without the suffix of its use. See docs/formats/rmaterial.md.
    core::MaterialAddressMode m_addressU = core::MaterialAddressMode::Repeat;
    core::MaterialAddressMode m_addressV = core::MaterialAddressMode::Repeat;
    core::MaterialFilter m_filter = core::MaterialFilter::Linear;
    std::uint8_t m_texCoordSet = 0; // 0 or 1.

    friend bool operator==(const MaterialSourceTexture&, const MaterialSourceTexture&) = default;
};

} // namespace reality::assetmeta
