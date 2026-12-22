#pragma once

#include <RealityCore/Math/Aabb.h>
#include <RealityCore/Math/Glm.h>

#include <cstdint>

namespace reality::renderer
{

// A MeshProxy in float, relative to the position of the camera. See RelativeScene. It is not the layout of the GPU.
struct MeshInstance
{
    glm::mat4 localToRelative{1.0f};
    core::Aabb bounds; // Relative to the camera, axes of the world.
    std::uint32_t proxyIndex = 0; // In SceneProxy::meshes.
    bool isMirrored = false; // Its scale has an odd number of negative axes: the front faces turn around.
};

} // namespace reality::renderer
