#pragma once

#include <RealityRenderer/Renderer/GpuCullingStats.h>

#include <cstdint>

namespace reality::renderer
{

// Of the last frame declared with SceneRenderer::AddPasses, and of the resources it has.
struct SceneRendererStats
{
    std::uint32_t meshes = 0; // Of SceneProxy::meshes.
    std::uint32_t culledMeshes = 0; // Outside of the view. Of an older frame, as culling.
    // Commands of drawIndexedIndirect in each geometry pass: one for each submesh, level of detail and pipeline that the
    // scene uses, whatever the number of meshes, and also if none is visible, which only the GPU knows. 0 if there is
    // nothing that these passes can draw. With occlusion they are given twice: those of the second time have only what
    // the first one deferred.
    std::uint32_t draws = 0;
    std::uint64_t triangles = 0; // In each geometry pass. Of an older frame, as culling.

    // On the GPU.
    std::uint32_t loadedMeshes = 0;
    std::uint32_t loadedMaterials = 0;
    std::uint32_t loadedTextures = 0;

    // With r.Culling.OnCpu, what the CPU chose in this frame.
    GpuCullingStats culling{};

    std::uint32_t punctualLights = 0; // Point and spot lights that can be seen, and are in the grid.
    std::uint32_t translucentDraws = 0; // Submeshes that blend. Those of two sides are drawn twice.

    // Shadow maps of the Sun drawn in this frame: again, what does not move, and over it, what does.
    std::uint32_t staticShadowCascades = 0;
    std::uint32_t movableShadowCascades = 0;
    bool isSunShadowRayTraced = false; // See r.Shadows.RayTraced.

    // Shadows of the point and spot lights, by faces: a point light has six.
    std::uint32_t shadowedLights = 0; // With a map that can be read.
    std::uint32_t staticShadowFaces = 0; // Drawn in this frame. 0 while neither the lights nor what is static change.
    std::uint32_t movableShadowFaces = 0;
    std::uint32_t waitingShadowLights = 0; // Seen, and left for another frame by the limit of faces.
    std::uint32_t usedShadowAtlasPercent = 0;

    // Acceleration structures. All 0 without ray tracing, see rhi::RayTracingSupport.
    std::uint32_t rayTracingMeshes = 0; // BLAS built.
    std::uint32_t rayTracingInstances = 0; // Of the TLAS of this frame.
    std::uint64_t rayTracingMeshMemory = 0; // Bytes of the BLAS.

    bool operator==(const SceneRendererStats&) const = default;
};

} // namespace reality::renderer
