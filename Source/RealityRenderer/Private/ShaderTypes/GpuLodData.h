#pragma once

#include <cstdint>

namespace reality::renderer
{

// A level of detail of a mesh: GpuLodData of Shaders/Scene/MeshTables.hlsli, an element of a structured buffer.
//
// Vertices are read by the shader from a bindless buffer, so all the meshes share the same pipelines, and those that
// lack a stream do not need others. The streams are those of docs/formats/rmesh.md, one after another. Positions are at
// byte 0.
struct GpuLodData
{
    static constexpr std::uint32_t kNoStream = 0xFFFFFFFF; // The mesh does not have it: zeros, or white.

    std::uint32_t vertexBuffer = 0; // rhi::BindlessBufferIndex.
    // Bytes from the start of the buffer.
    std::uint32_t attributesOffset = 0;
    std::uint32_t texCoords1Offset = kNoStream;
    std::uint32_t colorsOffset = kNoStream;

    float error = 0.0f; // core::MeshLod::m_error.
    std::uint32_t firstSubmesh = 0; // From the first one of LOD 0 of its mesh.
    std::uint32_t submeshCount = 0;
    std::uint32_t reserved0 = 0;
};

static_assert(sizeof(GpuLodData) == 32);

} // namespace reality::renderer
