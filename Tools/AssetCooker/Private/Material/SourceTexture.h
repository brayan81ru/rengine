#pragma once

#include <RealityCore/Formats/MaterialAddressMode.h>
#include <RealityCore/Formats/MaterialFilter.h>

#include <cstdint>
#include <string>

namespace reality::cooker
{

// A texture as a .rmaterial or .rmatinst writes it, not yet found.
struct SourceTexture
{
    std::string name; // In the shader.
    std::string path; // Asset path of the .dds.
    core::MaterialAddressMode addressU = core::MaterialAddressMode::Repeat;
    core::MaterialAddressMode addressV = core::MaterialAddressMode::Repeat;
    core::MaterialFilter filter = core::MaterialFilter::Linear;
    std::uint8_t texCoordSet = 0;
};

} // namespace reality::cooker
