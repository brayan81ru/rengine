#pragma once

#include "ShaderTypes/ViewConstants.h"

#include <RealityRHI/Platform/Extent2D.h>

#include <nvrhi/nvrhi.h>

#include <memory>

namespace reality::rendercore
{
class RenderGraph;
}

namespace reality::renderer
{

struct PreviousCamera;

struct RelativeCamera;
struct RendererContext;

// The camera, which the CPU sends to the GPU in every frame, in a volatile constant buffer with
// FramesInFlight::kMaxCount + 1 versions. The instances are in GpuScene.
//
// Ownership: SceneRenderer. Threads: the Render Thread.
class FrameBuffers
{
public:
    // nullptr, with the reason logged, if the buffer could not be created.
    static std::unique_ptr<FrameBuffers> Create(const RendererContext& context);

    FrameBuffers(const FrameBuffers&) = delete;
    FrameBuffers& operator=(const FrameBuffers&) = delete;

    static ViewConstants MakeViewConstants(const RelativeCamera& camera, float nearPlane, rhi::Extent2D extent,
                                           const PreviousCamera* previous = nullptr,
                                           glm::vec2 jitter = glm::vec2(0.0f)) noexcept;

    // Declares the pass that writes it, which is never culled: the first one of the scene. Volatile buffers are used
    // without declaring them.
    void AddUploadPass(rendercore::RenderGraph& graph, const ViewConstants& view);

    nvrhi::IBuffer* GetViewBuffer() const noexcept { return m_viewBuffer.Get(); }

private:
    FrameBuffers() = default;

    nvrhi::BufferHandle m_viewBuffer;
    ViewConstants m_view; // Until the graph is executed.
};

} // namespace reality::renderer
