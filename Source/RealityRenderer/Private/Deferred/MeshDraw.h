#pragma once

#include "Deferred/MeshPipelineVariant.h"
#include "ShaderTypes/DrawConstants.h"

#include <nvrhi/nvrhi.h>

#include <cstdint>

namespace reality::renderer
{

// A submesh to draw. See MeshDrawList.
struct MeshDraw
{
    nvrhi::IBuffer* indexBuffer = nullptr; // Of the MeshResources.
    nvrhi::Format indexFormat = nvrhi::Format::UNKNOWN;
    std::uint32_t firstIndex = 0;
    std::uint32_t indexCount = 0;
    DrawConstants constants;
    MeshPipelineVariant variant;
};

} // namespace reality::renderer
