#pragma once

#include "ShaderTypes/InstanceData.h"
#include "ShaderTypes/ViewConstants.h"

#include <RealityRHI/Platform/Extent2D.h>
#include <RealityRenderCore/RDG/RdgBufferId.h>

#include <nvrhi/nvrhi.h>

#include <cstdint>
#include <memory>
#include <span>

namespace reality::rendercore
{
class RenderGraph;
}

namespace reality::renderer
{

struct RelativeCamera;
struct RendererContext;

// What the CPU sends to the GPU in every frame: the camera and the instances.
//
// The camera goes in a volatile constant buffer, with FramesInFlight::kMaxCount + 1 versions. The instances, in a
// buffer that stays from frame to frame: it is written in the queue of the GPU, in order with its previous uses, so one
// copy is enough. It doubles its size when it is full.
//
// Ownership: SceneRenderer. Threads: the Render Thread.
class FrameBuffers
{
public:
    // nullptr, with the reason logged, if a buffer could not be created.
    static std::unique_ptr<FrameBuffers> Create(const RendererContext& context);

    FrameBuffers(const FrameBuffers&) = delete;
    FrameBuffers& operator=(const FrameBuffers&) = delete;

    static ViewConstants MakeViewConstants(const RelativeCamera& camera, float nearPlane, rhi::Extent2D extent) noexcept;

    // Declares the pass that writes both, which is never culled: the first one of the scene. Every later pass that
    // reads the instances declares it with the id that is returned. Invalid, with the reason logged, if the buffer
    // could not grow: draw no mesh. instances must live until the graph has been executed.
    rendercore::RdgBufferId AddUploadPass(rendercore::RenderGraph& graph, const ViewConstants& view,
                                          std::span<const InstanceData> instances);

    nvrhi::IBuffer* GetViewBuffer() const noexcept { return m_viewBuffer.Get(); }

    // Structured, in the ShaderResource state outside of the graph. It changes when it grows: ask for it after
    // AddUploadPass.
    nvrhi::IBuffer* GetInstanceBuffer() const noexcept { return m_instanceBuffer.Get(); }

private:
    explicit FrameBuffers(const RendererContext& context) noexcept;

    bool CreateInstanceBuffer(std::uint32_t capacity);

    const RendererContext& m_context;
    nvrhi::BufferHandle m_viewBuffer;
    nvrhi::BufferHandle m_instanceBuffer;
    std::uint32_t m_instanceCapacity = 0;
    ViewConstants m_view; // Until the graph is executed.
};

} // namespace reality::renderer
