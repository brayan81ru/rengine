#pragma once

#include <Material/ImportedTexture.h>
#include <Texture/TextureVariant.h>

#include <cstddef>
#include <cstdint>
#include <string>

namespace reality::cooker
{

// A texture of a material bound to one of the textures that will be cooked.
struct BoundTexture
{
    std::string name; // Of the shader.
    std::size_t source = 0; // Of TextureLibrary.
    TextureVariant variant = TextureVariant::Color;
    core::MaterialAddressMode addressU = core::MaterialAddressMode::Repeat;
    core::MaterialAddressMode addressV = core::MaterialAddressMode::Repeat;
    core::MaterialFilter filter = core::MaterialFilter::Linear;
    std::uint8_t texCoordSet = 0;
};

} // namespace reality::cooker
