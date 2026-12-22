#pragma once

#include "ShaderTypes/InstanceData.h"

#include <RealityCore/Formats/MeshSubmesh.h>
#include <RealityRHI/Bindless/BindlessBufferIndex.h>

#include <nvrhi/nvrhi.h>

#include <cstdint>
#include <vector>

namespace reality::renderer
{

// A level of detail of a mesh on the GPU. See MeshResources.
struct GpuMeshLod
{
    // All the streams, one after another, in the layout of InstanceData: positions, attributes and, if the mesh has
    // them, second texture coordinates and colors. Always in the ShaderResource state.
    nvrhi::BufferHandle vertexBuffer;
    rhi::BindlessBufferIndex vertexBufferIndex = rhi::BindlessBufferIndex::Invalid;
    std::uint32_t attributesOffset = 0;
    std::uint32_t texCoords1Offset = InstanceData::kNoStream;
    std::uint32_t colorsOffset = InstanceData::kNoStream;

    nvrhi::BufferHandle indexBuffer; // Always in the IndexBuffer state.
    nvrhi::Format indexFormat = nvrhi::Format::UNKNOWN; // R16_UINT or R32_UINT.

    std::vector<core::MeshSubmesh> submeshes; // With the ranges of indexBuffer.
};

} // namespace reality::renderer
