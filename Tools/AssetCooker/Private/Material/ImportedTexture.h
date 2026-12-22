#pragma once

#include <Material/MaterialTextureSlot.h>

#include <RealityCore/Formats/MaterialAddressMode.h>
#include <RealityCore/Formats/MaterialFilter.h>

#include <cstdint>
#include <string>

namespace reality::cooker
{

// A texture of a source material, not yet found.
struct ImportedTexture
{
    MaterialTextureSlot slot = MaterialTextureSlot::BaseColor;
    std::string reference; // As Assimp gives it: a path written in the source, or "*N" if embedded.
    core::MaterialAddressMode addressU = core::MaterialAddressMode::Repeat;
    core::MaterialAddressMode addressV = core::MaterialAddressMode::Repeat;
    core::MaterialFilter filter = core::MaterialFilter::Linear;
    std::uint8_t texCoordSet = 0;
};

} // namespace reality::cooker
