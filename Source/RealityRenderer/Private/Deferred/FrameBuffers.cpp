#include "Deferred/FrameBuffers.h"

#include "RendererContext.h"
#include "Resources/GpuFactory.h"

#include "Deferred/PreviousCamera.h"

#include <RealityCore/Math/WorldOrigin.h>
#include <RealityRHI/Swapchain/FramesInFlight.h>
#include <RealityRenderCore/RDG/RdgPassContext.h>
#include <RealityRenderCore/RDG/RenderGraph.h>
#include <RealityRenderer/Scene/RelativeCamera.h>
#include <ShaderLayouts/GBuffer/Mesh.h>

#include <nvrhi/utils.h>

#include <cstdint>
#include <utility>

namespace reality::renderer
{
namespace
{

static_assert(shaderlayout::GBuffer::Mesh::ViewConstants::Matches<ViewConstants>());

} // namespace

std::unique_ptr<FrameBuffers> FrameBuffers::Create(const RendererContext& context)
{
    std::unique_ptr<FrameBuffers> buffers(new FrameBuffers());
    buffers->m_viewBuffer = GpuFactory::CreateBuffer(
        context.device,
        nvrhi::utils::CreateVolatileConstantBufferDesc(static_cast<std::uint32_t>(sizeof(ViewConstants)), "View",
                                                       rhi::FramesInFlight::kMaxCount + 1));
    return buffers->m_viewBuffer ? std::move(buffers) : nullptr;
}

ViewConstants FrameBuffers::MakeViewConstants(const RelativeCamera& camera, float nearPlane, rhi::Extent2D extent,
                                              const PreviousCamera* previous, glm::vec2 jitter) noexcept
{
    ViewConstants view;
    view.extent = glm::vec2(static_cast<float>(extent.width), static_cast<float>(extent.height));
    view.inverseExtent = 1.0f / view.extent;
    view.jitter = jitter;
    // In clip space, so that it is the same number of pixels at every depth.
    const glm::vec2 offset = jitter * view.inverseExtent * glm::vec2(2.0f, -2.0f);
    view.viewProjection = glm::translate(glm::mat4(1.0f), glm::vec3(offset, 0.0f)) * camera.viewProjection;
    view.inverseViewProjection = glm::mat4(glm::inverse(glm::dmat4(view.viewProjection)));
    view.previousViewProjection = previous == nullptr
        ? camera.viewProjection
        : glm::translate(previous->viewProjection, core::WorldOrigin(previous->origin).ToRelative(camera.origin));
    view.nearPlane = nearPlane;
    view.exposure = camera.exposure;
    return view;
}

void FrameBuffers::AddUploadPass(rendercore::RenderGraph& graph, const ViewConstants& view)
{
    m_view = view;
    rendercore::RdgPassBuilder pass = graph.AddPass("UploadFrame", rendercore::RdgPassKind::Copy);
    pass.Flags(rendercore::RdgPassFlags::NeverCull);
    pass.Execute([this](const rendercore::RdgPassContext& context) {
        context.GetCommandList().writeBuffer(m_viewBuffer, &m_view, sizeof(m_view));
    });
}

} // namespace reality::renderer
