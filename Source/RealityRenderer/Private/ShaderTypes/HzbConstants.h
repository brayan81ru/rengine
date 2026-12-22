#pragma once

#include <RealityCore/Math/Glm.h>

#include <cstdint>

namespace reality::renderer
{

// HzbConstants of Shaders/HZB/BuildHzb.hlsl, push constants. See HzbPass.
struct HzbConstants
{
    glm::uvec2 sourceExtent{1}; // Texels of what is read: the depth, or the previous mip. Beyond, it counts as 1.
    glm::uvec2 outputExtent{1}; // Of the first mip that is written.
    std::uint32_t outputCount = 1; // Mips to write, up to HzbPass::kMipsPerDispatch.
};

} // namespace reality::renderer
