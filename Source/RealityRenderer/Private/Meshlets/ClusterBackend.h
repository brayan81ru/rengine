#pragma once

#include <cstdint>

namespace reality::renderer
{

// How the visible clusters reach the rasterizer. What is visible is chosen before, by the same shaders, and both read
// the same vertices with the same function, so the image is the same one.
enum class ClusterBackend : std::uint8_t
{
    // One group of the mesh shader for each cluster, with dispatchMeshIndirect. There is no task shader: ClusterCulling
    // has already done its work. Needs rhi::DeviceFeature::MeshShader.
    MeshShader,

    // The fallback, such as in MoltenVK: a compute shader writes the triangles of all the clusters of a pipeline in one
    // index buffer, and one drawIndexedIndirect draws it. An index is place in the list << 6 | vertex of the cluster, so
    // the vertices of a cluster are shaded once.
    // Source: Wihlidal, "Optimizing the Graphics Pipeline with Compute", GDC 2016.
    IndexBuffer,
};

} // namespace reality::renderer
