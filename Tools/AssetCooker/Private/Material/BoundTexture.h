#pragma once

#include <Material/ImportedTexture.h>
#include <Texture/TextureVariant.h>

#include <cstddef>
#include <cstdint>
#include <string_view>

namespace reality::cooker
{

// A texture of a material bound to one of the textures that will be cooked.
struct BoundTexture
{
    std::string_view name; // One of CorePbrMaterial.
    std::size_t source = 0; // Of TextureLibrary.
    TextureVariant variant = TextureVariant::Color;
    core::MaterialAddressMode addressU = core::MaterialAddressMode::Repeat;
    core::MaterialAddressMode addressV = core::MaterialAddressMode::Repeat;
    core::MaterialFilter filter = core::MaterialFilter::Linear;
    std::uint8_t texCoordSet = 0;
};

} // namespace reality::cooker
