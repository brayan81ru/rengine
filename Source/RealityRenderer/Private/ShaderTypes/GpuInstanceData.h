#pragma once

#include <RealityCore/Math/Glm.h>

#include <cstdint>

namespace reality::renderer
{

// An object of the scene that stays in the GPU: GpuInstanceData of Shaders/Scene/Instance.hlsli, an element of a
// structured buffer. See ViewConstants and GpuScene.
//
// Nothing here depends on the camera: the translation, which is relative to it, is in its own buffer of float4.
struct GpuInstanceData
{
    static constexpr std::uint32_t kFlagActive = 1u << 0; // Off: the slot is free, and nothing else is valid.
    static constexpr std::uint32_t kFlagSelected = 1u << 1; // MeshProxy::isSelected.
    // It goes through the clusters, and not through the LODs. See GpuMeshData::firstNode.
    static constexpr std::uint32_t kFlagClusters = 1u << 2;
    // MeshProxy::isCastingShadows with some submesh that does not blend, by whether it is movable: one of them, or
    // none. Two flags and not one that means the opposite, because CullingConstants::requiredFlags can only ask for
    // those that are on.
    static constexpr std::uint32_t kFlagStaticCaster = 1u << 3;
    static constexpr std::uint32_t kFlagMovableCaster = 1u << 4;
    static constexpr std::uint32_t kFlagCaster = 1u << 5; // With any of both: a light that moves draws them in one culling.

    // Rows of the 3x3 matrix from the space of the mesh to the one of the world; w is 0.
    // relative = float3(dot(localToWorld[0].xyz, p), ...) + translation.
    glm::vec4 localToWorld[3] = {glm::vec4(1.0f, 0.0f, 0.0f, 0.0f), glm::vec4(0.0f, 1.0f, 0.0f, 0.0f),
                                 glm::vec4(0.0f, 0.0f, 1.0f, 0.0f)};

    // Rows of its cofactors, for normals; w is 0. Scaled by any positive factor: normalize the result. Unlike the
    // inverse transpose, they exist with a scale of zero.
    glm::vec4 normalToWorld[3] = {glm::vec4(1.0f, 0.0f, 0.0f, 0.0f), glm::vec4(0.0f, 1.0f, 0.0f, 0.0f),
                                  glm::vec4(0.0f, 0.0f, 1.0f, 0.0f)};

    glm::vec3 boundsCenter{0.0f}; // MeshProxy::localBounds, in the space of the mesh.
    float orientation = 1.0f; // -1 if MeshInstance::isMirrored: multiplies the cofactors and the sign of the bitangent.
    glm::vec3 boundsExtents{0.0f}; // Half of the size.
    float maxScale = 1.0f; // The length of the longest column of the matrix: errors and radii are multiplied by it.

    std::uint32_t mesh = 0; // Of GpuMeshData.
    std::uint32_t firstDraw = 0; // Of InstanceDrawData.
    std::uint32_t flags = 0;
    std::uint32_t outlineColor = 0; // MeshProxy::outlineColor.
};

static_assert(sizeof(GpuInstanceData) == 144);

} // namespace reality::renderer
