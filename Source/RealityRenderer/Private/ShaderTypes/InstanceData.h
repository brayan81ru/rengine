#pragma once

#include <RealityCore/Math/Glm.h>

#include <cstdint>

namespace reality::renderer
{

// A mesh to draw, with the level of detail already chosen: InstanceData of Shaders/Scene/Instance.hlsli, an element of
// a structured buffer. See ViewConstants.
//
// Vertices are read by the shader from a bindless buffer, so all the meshes share the same pipelines, and those that
// lack a stream do not need others. The streams are those of docs/formats/rmesh.md, one after another. Positions
// are at byte 0.
struct InstanceData
{
    static constexpr std::uint32_t kNoStream = 0xFFFFFFFF; // The mesh does not have it: zeros, or white.

    // The first three rows of the matrix from the space of the mesh to the one relative to the camera:
    // x = dot(localToRelative[0], float4(position, 1)). Tangents use only the xyz of each row.
    glm::vec4 localToRelative[3] = {glm::vec4(1.0f, 0.0f, 0.0f, 0.0f), glm::vec4(0.0f, 1.0f, 0.0f, 0.0f),
                                    glm::vec4(0.0f, 0.0f, 1.0f, 0.0f)};

    // Rows of the cofactors of its 3x3 part, for normals; w is 0. Scaled by any positive factor: normalize the result.
    // Unlike the inverse transpose, they exist with a scale of zero.
    glm::vec4 normalToRelative[3] = {glm::vec4(1.0f, 0.0f, 0.0f, 0.0f), glm::vec4(0.0f, 1.0f, 0.0f, 0.0f),
                                     glm::vec4(0.0f, 0.0f, 1.0f, 0.0f)};

    std::uint32_t vertexBuffer = 0; // rhi::BindlessBufferIndex.
    // Bytes from the start of the buffer.
    std::uint32_t attributesOffset = 0;
    std::uint32_t texCoords1Offset = kNoStream;
    std::uint32_t colorsOffset = kNoStream;

    // -1 if MeshInstance::isMirrored, else 1. Multiplies the cofactors, so that normals still point outwards, and the
    // handedness of the tangent.
    float orientation = 1.0f;
    // The stride of a struct with float4 is a multiple of 16.
    std::uint32_t reserved0 = 0;
    std::uint32_t reserved1 = 0;
    std::uint32_t reserved2 = 0;
};

static_assert(sizeof(InstanceData) == 128);

} // namespace reality::renderer
