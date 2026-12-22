#pragma once

#include <cstdint>

namespace reality::renderer
{

// Of each draw of a mesh: DrawConstants of Shaders/Scene/Draw.hlsli, push constants. See ViewConstants.
struct DrawConstants
{
    std::uint32_t instanceIndex = 0; // Of InstanceData.
    std::uint32_t materialIndex = 0; // Of MaterialData.
};

} // namespace reality::renderer
