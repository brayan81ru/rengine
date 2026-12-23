#include "Resources/DynamicBuffer.h"

#include "RendererContext.h"
#include "RendererLogCategories.h"
#include "Resources/GpuFactory.h"

#include <RealityCore/Assert/Assert.h>
#include <RealityCore/Log/Log.h>
#include <RealityRenderCore/RDG/RdgPassContext.h>
#include <RealityRenderCore/RDG/RenderGraph.h>

#include <limits>
#include <utility>

namespace reality::renderer
{

DynamicBuffer::DynamicBuffer(const RendererContext& context, std::string name, std::uint32_t stride,
                             bool isIndirectArguments) noexcept
    : m_context(context)
    , m_name(std::move(name))
    , m_stride(stride)
    , m_isIndirectArguments(isIndirectArguments)
{
}

std::unique_ptr<DynamicBuffer> DynamicBuffer::Create(const RendererContext& context, std::string name,
                                                     std::uint32_t stride, std::uint32_t capacity,
                                                     bool isIndirectArguments)
{
    REALITY_ASSERT(stride != 0 && capacity != 0);
    std::unique_ptr<DynamicBuffer> buffer(new DynamicBuffer(context, std::move(name), stride, isIndirectArguments));
    return buffer->Grow(capacity) ? std::move(buffer) : nullptr;
}

rendercore::RdgBufferId DynamicBuffer::AddUploadPass(rendercore::RenderGraph& graph, std::span<const std::byte> data)
{
    REALITY_ASSERT(data.size() % m_stride == 0);
    if (data.empty())
    {
        return rendercore::RdgBufferId::Invalid;
    }
    const std::uint64_t count = data.size() / m_stride;
    if (count > m_capacity)
    {
        std::uint64_t capacity = m_capacity;
        while (capacity < count)
        {
            capacity *= 2;
        }
        if (capacity > std::numeric_limits<std::uint32_t>::max())
        {
            REALITY_LOG(LogRenderer, Error, "The buffer '{}' cannot have {} elements", m_name, count);
            return rendercore::RdgBufferId::Invalid;
        }
        if (!Grow(static_cast<std::uint32_t>(capacity)))
        {
            return rendercore::RdgBufferId::Invalid;
        }
    }

    const rendercore::RdgBufferId id = Import(graph);
    rendercore::RdgPassBuilder pass = graph.AddPass("UploadDynamicBuffer", rendercore::RdgPassKind::Copy);
    pass.Write(id, rendercore::RdgAccess::CopyWrite, rendercore::RdgLoad::Discard);
    pass.Execute([id, data](const rendercore::RdgPassContext& context) {
        context.GetCommandList().writeBuffer(&context.GetBuffer(id), data.data(), data.size());
    });
    return id;
}

rendercore::RdgBufferId DynamicBuffer::Import(rendercore::RenderGraph& graph) const
{
    return graph.ImportBuffer(m_name.c_str(), *m_buffer);
}

bool DynamicBuffer::Grow(std::uint32_t capacity)
{
    nvrhi::BufferDesc desc;
    desc.byteSize = std::uint64_t{capacity} * m_stride;
    desc.structStride = m_stride;
    desc.isDrawIndirectArgs = m_isIndirectArguments;
    desc.debugName = m_name;
    desc.enableAutomaticStateTracking(nvrhi::ResourceStates::ShaderResource);
    nvrhi::BufferHandle buffer = GpuFactory::CreateBuffer(m_context.device, desc);
    if (!buffer)
    {
        return false;
    }
    m_buffer = buffer;
    m_capacity = capacity;
    return true;
}

} // namespace reality::renderer
