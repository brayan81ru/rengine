#pragma once

#include "GpuScene/SceneBindings.h"

#include <RealityRenderCore/RDG/RdgAccelStructId.h>

#include <nvrhi/nvrhi.h>

#include <cstdint>

namespace reality::renderer
{

// What a pass needs, besides SceneBindings, to trace rays and to read the triangle and the material of a hit. The pass is
// Compute and uses ray queries: see docs/architecture/raytracing.md for the reason and for the functions of
// Shaders/RayTracing/RayScene.hlsli, which declares these bindings.
//
// The set of the pass, the one after SceneBindings, starts with:
//
//   kTlasSlot     RayTracingAccelStruct     tlas
//   kIndicesSlot  StructuredBuffer<uint>    indices
//   kFirstPassSlot and on                   what is only of the pass
//
// The pass declares Read(tlas) and SceneBufferIds::DeclareReads. The graph does not know the indices, see
// MeshTables::GetIndexBuffer.
//
// Ownership: of nothing. Lifetime: the graph of the frame. Threads: the Render Thread.
struct RayTracingView
{
    static constexpr std::uint32_t kTlasSlot = SceneBindings::kFirstPassSlot;
    static constexpr std::uint32_t kIndicesSlot = kTlasSlot + 1;
    static constexpr std::uint32_t kFirstPassSlot = kTlasSlot + 2;

    // Masks of the rays, as in RayScene.hlsli: every object, or only those with MeshProxy::isCastingShadows.
    static constexpr std::uint32_t kAllRays = 0xFF;
    static constexpr std::uint32_t kCasterRays = 0x02;

    rendercore::RdgAccelStructId tlas = rendercore::RdgAccelStructId::Invalid; // RayTracingScene::AddBuildPass.
    nvrhi::IBuffer* indices = nullptr; // MeshTables::GetIndexBuffer.

    // How far from LOD 0, which is what the rays see, the surface that raster drew may be: meters for each meter of
    // distance to the camera. 1 / CullingView::errorScale of the main view, as ShadowConstants::receiverError. A ray that
    // leaves a pixel starts that far along the normal, or it could hit its own surface. Not a limit with r.Mesh.Lod > 0.
    float receiverError = 0.0f;

    // false: without ray tracing, or the scene could not be uploaded in this frame. Use the raster technique.
    bool IsValid() const noexcept
    {
        return tlas != rendercore::RdgAccelStructId::Invalid && indices != nullptr;
    }
};

} // namespace reality::renderer
