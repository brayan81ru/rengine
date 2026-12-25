#pragma once

#include <RealityRenderCore/RDG/RdgAccess.h>
#include <RealityRenderCore/RDG/RdgBufferId.h>

namespace reality::rendercore
{
class RdgPassBuilder;
}

namespace reality::renderer
{

// The buffers of GpuScene in the graph of a frame. Every pass that uses SceneBindings declares them with DeclareReads.
struct SceneBufferIds
{
    rendercore::RdgBufferId instances = rendercore::RdgBufferId::Invalid; // GpuInstanceData.
    rendercore::RdgBufferId translations = rendercore::RdgBufferId::Invalid; // float4, relative to the camera; w is 0.
    rendercore::RdgBufferId draws = rendercore::RdgBufferId::Invalid; // InstanceDrawData.
    rendercore::RdgBufferId commandIndices = rendercore::RdgBufferId::Invalid; // DrawBatches::GetCommandIndices.
    rendercore::RdgBufferId previousTransforms = rendercore::RdgBufferId::Invalid; // GpuPreviousTransform.

    // Whether the upload succeeded. If not, nothing of the scene can be drawn.
    bool IsValid() const noexcept
    {
        return instances != rendercore::RdgBufferId::Invalid && translations != rendercore::RdgBufferId::Invalid
            && draws != rendercore::RdgBufferId::Invalid && commandIndices != rendercore::RdgBufferId::Invalid
            && previousTransforms != rendercore::RdgBufferId::Invalid;
    }

    // Requires IsValid (asserted). access: of shaders.
    void DeclareReads(rendercore::RdgPassBuilder& pass, rendercore::RdgAccess access) const;
};

} // namespace reality::renderer
