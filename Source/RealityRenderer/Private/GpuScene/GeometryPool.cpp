#include "GpuScene/GeometryPool.h"

#include "RendererContext.h"
#include "RendererLogCategories.h"
#include "Resources/GpuFactory.h"

#include <RealityCore/Assert/Assert.h>
#include <RealityCore/Log/Log.h>
#include <RealityRHI/Resources/ResourceUploader.h>

#include <limits>
#include <utility>

namespace reality::renderer
{

GeometryPool::GeometryPool(const RendererContext& context, std::string name, std::uint32_t stride,
                           std::uint32_t capacity, bool isIndexBuffer)
    : m_context(context)
    , m_name(std::move(name))
    , m_stride(stride)
    , m_isIndexBuffer(isIndexBuffer)
    , m_ranges(capacity)
{
}

std::unique_ptr<GeometryPool> GeometryPool::Create(const RendererContext& context, std::string name,
                                                   std::uint32_t stride, std::uint32_t capacity, bool isIndexBuffer)
{
    REALITY_ASSERT(stride != 0 && stride % 4 == 0 && capacity != 0);
    std::unique_ptr<GeometryPool> pool(new GeometryPool(context, std::move(name), stride, capacity, isIndexBuffer));
    pool->m_buffer = pool->CreateBuffer(capacity);
    return pool->m_buffer ? std::move(pool) : nullptr;
}

std::optional<std::uint32_t> GeometryPool::Add(std::span<const std::byte> data, rhi::ResourceUploader& uploader)
{
    REALITY_ASSERT(!data.empty() && data.size() % m_stride == 0);
    const std::uint64_t count = data.size() / m_stride;
    constexpr std::uint64_t kMaxCapacity = std::numeric_limits<std::uint32_t>::max();
    if (count == 0 || count > kMaxCapacity)
    {
        REALITY_LOG(LogRenderer, Error, "The buffer '{}' cannot have {} elements more", m_name, count);
        return std::nullopt;
    }
    const std::optional<std::uint32_t> first = Allocate(static_cast<std::uint32_t>(count), uploader);
    if (first && !Write(*first, data, uploader))
    {
        m_ranges.Free(*first, static_cast<std::uint32_t>(count));
        return std::nullopt;
    }
    return first;
}

std::optional<std::uint32_t> GeometryPool::Allocate(std::uint32_t count, rhi::ResourceUploader& uploader)
{
    REALITY_ASSERT(count != 0);
    std::optional<std::uint32_t> first = m_ranges.Allocate(count);
    if (!first)
    {
        constexpr std::uint64_t kMaxCapacity = std::numeric_limits<std::uint32_t>::max();
        const std::uint32_t end = m_ranges.GetEnd();
        std::uint64_t capacity = m_ranges.GetCapacity();
        while (capacity - end < count)
        {
            capacity *= 2;
        }
        if (capacity > kMaxCapacity)
        {
            REALITY_LOG(LogRenderer, Error, "The buffer '{}' cannot have {} elements more", m_name, count);
            return std::nullopt;
        }
        const nvrhi::BufferHandle buffer = CreateBuffer(static_cast<std::uint32_t>(capacity));
        // Submitted at once: the copy also writes the free ranges between the used ones, and the next Add may write
        // there. The uploader does not order two writes of the same bytes within a Submit.
        if (!buffer || !uploader.CopyBuffer(*buffer, *m_buffer, std::uint64_t{end} * m_stride) || !uploader.Submit())
        {
            REALITY_LOG(LogRenderer, Error, "The buffer '{}' could not grow to {} elements", m_name, capacity);
            return std::nullopt;
        }
        m_buffer = buffer;
        m_ranges.Grow(static_cast<std::uint32_t>(capacity));
        first = m_ranges.Allocate(count);
        REALITY_ASSERT(first.has_value());
    }
    return first;
}

bool GeometryPool::Write(std::uint32_t first, std::span<const std::byte> data, rhi::ResourceUploader& uploader)
{
    REALITY_ASSERT(!data.empty() && data.size() % m_stride == 0);
    return uploader.UploadBuffer(*m_buffer, data, std::uint64_t{first} * m_stride);
}

void GeometryPool::Release(std::uint32_t first, std::uint32_t count)
{
    m_ranges.Free(first, count);
}

nvrhi::BufferHandle GeometryPool::CreateBuffer(std::uint32_t capacity) const
{
    nvrhi::BufferDesc desc;
    desc.byteSize = std::uint64_t{capacity} * m_stride;
    desc.debugName = m_name;
    if (m_isIndexBuffer)
    {
        desc.isIndexBuffer = true;
        desc.isAccelStructBuildInput = m_context.isRayTracing;
        nvrhi::ResourceStates state = nvrhi::ResourceStates::IndexBuffer;
        if (m_context.isRayTracing)
        {
            desc.structStride = m_stride; // The shaders read the triangles that the rays hit.
            state = state | nvrhi::ResourceStates::ShaderResource;
        }
        desc.enableAutomaticStateTracking(state);
    }
    else
    {
        desc.structStride = m_stride;
        desc.enableAutomaticStateTracking(nvrhi::ResourceStates::ShaderResource);
    }
    return GpuFactory::CreateBuffer(m_context.device, desc);
}

} // namespace reality::renderer
