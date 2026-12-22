#include "Deferred/FrameBuffers.h"

#include "RendererContext.h"
#include "Resources/GpuFactory.h"

#include <RealityRHI/Swapchain/FramesInFlight.h>
#include <RealityRenderCore/RDG/RdgPassContext.h>
#include <RealityRenderCore/RDG/RenderGraph.h>
#include <RealityRenderer/Scene/RelativeCamera.h>
#include <ShaderLayouts/GBuffer/Mesh.h>

#include <nvrhi/utils.h>

#include <algorithm>
#include <limits>

namespace reality::renderer
{
namespace
{

static_assert(shaderlayout::GBuffer::Mesh::ViewConstants::Matches<ViewConstants>());

constexpr std::uint32_t kInitialInstanceCapacity = 1024;

} // namespace

FrameBuffers::FrameBuffers(const RendererContext& context) noexcept
    : m_context(context)
{
}

std::unique_ptr<FrameBuffers> FrameBuffers::Create(const RendererContext& context)
{
    std::unique_ptr<FrameBuffers> buffers(new FrameBuffers(context));
    buffers->m_viewBuffer = GpuFactory::CreateBuffer(
        context.device,
        nvrhi::utils::CreateVolatileConstantBufferDesc(static_cast<std::uint32_t>(sizeof(ViewConstants)), "View",
                                                       rhi::FramesInFlight::kMaxCount + 1));
    if (!buffers->m_viewBuffer || !buffers->CreateInstanceBuffer(kInitialInstanceCapacity))
    {
        return nullptr;
    }
    return buffers;
}

ViewConstants FrameBuffers::MakeViewConstants(const RelativeCamera& camera, float nearPlane,
                                              rhi::Extent2D extent) noexcept
{
    ViewConstants view;
    view.viewProjection = camera.viewProjection;
    view.inverseViewProjection = glm::mat4(glm::inverse(glm::dmat4(camera.viewProjection)));
    view.extent = glm::vec2(static_cast<float>(extent.width), static_cast<float>(extent.height));
    view.inverseExtent = 1.0f / view.extent;
    view.nearPlane = nearPlane;
    view.exposure = camera.exposure;
    return view;
}

rendercore::RdgBufferId FrameBuffers::AddUploadPass(rendercore::RenderGraph& graph, const ViewConstants& view,
                                                    std::span<const InstanceData> instances)
{
    m_view = view;
    bool hasRoom = true;
    if (instances.size() > m_instanceCapacity)
    {
        std::uint64_t capacity = m_instanceCapacity;
        while (capacity < instances.size())
        {
            capacity *= 2;
        }
        hasRoom = capacity <= std::numeric_limits<std::uint32_t>::max()
            && CreateInstanceBuffer(static_cast<std::uint32_t>(capacity));
    }

    rendercore::RdgPassBuilder pass = graph.AddPass("UploadFrame", rendercore::RdgPassKind::Copy);
    pass.Flags(rendercore::RdgPassFlags::NeverCull);
    if (!hasRoom)
    {
        pass.Execute([this](const rendercore::RdgPassContext& context) {
            context.GetCommandList().writeBuffer(m_viewBuffer, &m_view, sizeof(m_view));
        });
        return rendercore::RdgBufferId::Invalid;
    }

    const rendercore::RdgBufferId id = graph.ImportBuffer("Instances", *m_instanceBuffer);
    pass.Write(id, rendercore::RdgAccess::CopyWrite, rendercore::RdgLoad::Discard);
    pass.Execute([this, id, instances](const rendercore::RdgPassContext& context) {
        nvrhi::ICommandList& commands = context.GetCommandList();
        commands.writeBuffer(m_viewBuffer, &m_view, sizeof(m_view));
        if (!instances.empty())
        {
            commands.writeBuffer(&context.GetBuffer(id), instances.data(), instances.size_bytes());
        }
    });
    return id;
}

bool FrameBuffers::CreateInstanceBuffer(std::uint32_t capacity)
{
    nvrhi::BufferDesc desc;
    desc.byteSize = std::uint64_t{capacity} * sizeof(InstanceData);
    desc.structStride = sizeof(InstanceData);
    desc.debugName = "Instances";
    desc.enableAutomaticStateTracking(nvrhi::ResourceStates::ShaderResource);
    nvrhi::BufferHandle buffer = GpuFactory::CreateBuffer(m_context.device, desc);
    if (!buffer)
    {
        return false;
    }
    m_instanceBuffer = buffer;
    m_instanceCapacity = capacity;
    return true;
}

} // namespace reality::renderer
