#include "GpuScene/PersistentBuffer.h"

#include "RendererContext.h"
#include "RendererLogCategories.h"
#include "Resources/GpuFactory.h"

#include <RealityCore/Assert/Assert.h>
#include <RealityCore/Log/Log.h>
#include <RealityRenderCore/RDG/RdgPassContext.h>
#include <RealityRenderCore/RDG/RenderGraph.h>

#include <algorithm>
#include <cstring>
#include <limits>
#include <utility>

namespace reality::renderer
{
namespace
{

// Sending these bytes again costs less than one more copy.
constexpr std::uint32_t kMaxGapBytes = 1024;

nvrhi::BufferHandle CreateBuffer(const RendererContext& context, const std::string& name, std::uint32_t stride,
                                 std::uint32_t capacity)
{
    nvrhi::BufferDesc desc;
    desc.byteSize = std::uint64_t{capacity} * stride;
    desc.structStride = stride;
    desc.debugName = name;
    desc.enableAutomaticStateTracking(nvrhi::ResourceStates::ShaderResource);
    return GpuFactory::CreateBuffer(context.device, desc);
}

} // namespace

PersistentBuffer::PersistentBuffer(const RendererContext& context, std::string name, std::uint32_t stride) noexcept
    : m_context(context)
    , m_name(std::move(name))
    , m_stride(stride)
{
}

std::unique_ptr<PersistentBuffer> PersistentBuffer::Create(const RendererContext& context, std::string name,
                                                           std::uint32_t stride, std::uint32_t capacity)
{
    REALITY_ASSERT(stride != 0 && stride % 4 == 0 && capacity != 0);
    std::unique_ptr<PersistentBuffer> buffer(new PersistentBuffer(context, std::move(name), stride));
    buffer->m_buffer = CreateBuffer(context, buffer->m_name, stride, capacity);
    buffer->m_capacity = capacity;
    return buffer->m_buffer ? std::move(buffer) : nullptr;
}

void PersistentBuffer::Write(std::uint32_t first, std::span<const std::byte> data)
{
    REALITY_ASSERT(data.size() % m_stride == 0);
    const auto addDirty = [this](std::uint32_t begin, std::uint32_t count) {
        if (!m_dirty.empty() && m_dirty.back().first + m_dirty.back().count == begin)
        {
            m_dirty.back().count += count;
        }
        else
        {
            m_dirty.push_back({begin, count});
        }
    };

    const auto count = static_cast<std::uint32_t>(data.size() / m_stride);
    const auto previousCount = static_cast<std::uint32_t>(m_data.size() / m_stride);
    const std::size_t end = (std::size_t{first} + count) * m_stride;
    if (count == 0)
    {
        return;
    }
    if (end > m_data.size())
    {
        m_data.resize(end);
        // The GPU has nothing there, not even the zeros.
        addDirty(previousCount, first + count - previousCount);
    }
    for (std::uint32_t i = 0; i < count; ++i)
    {
        const std::byte* const source = data.data() + std::size_t{i} * m_stride;
        std::byte* const destination = m_data.data() + (std::size_t{first} + i) * m_stride;
        if (std::memcmp(destination, source, m_stride) != 0)
        {
            std::memcpy(destination, source, m_stride);
            if (first + i < previousCount)
            {
                addDirty(first + i, 1);
            }
        }
    }
}

rendercore::RdgBufferId PersistentBuffer::AddUploadPass(rendercore::RenderGraph& graph)
{
    m_uploadedBytes = 0;
    // Those of a graph that was never executed: the GPU does not have them.
    m_dirty.insert(m_dirty.end(), m_uploading.begin(), m_uploading.end());
    m_uploading.clear();

    const std::uint64_t count = m_data.size() / m_stride;
    if (count > m_capacity)
    {
        std::uint64_t capacity = m_capacity;
        while (capacity < count)
        {
            capacity *= 2;
        }
        const nvrhi::BufferHandle buffer = capacity <= std::numeric_limits<std::uint32_t>::max()
            ? CreateBuffer(m_context, m_name, m_stride, static_cast<std::uint32_t>(capacity))
            : nullptr;
        if (!buffer)
        {
            REALITY_LOG(LogRenderer, Error, "The buffer '{}' could not grow to {} elements", m_name, count);
            return rendercore::RdgBufferId::Invalid;
        }
        m_buffer = buffer;
        m_capacity = static_cast<std::uint32_t>(capacity);
        m_dirty.assign(1, {0, static_cast<std::uint32_t>(count)});
    }

    const rendercore::RdgBufferId id = graph.ImportBuffer(m_name.c_str(), *m_buffer);
    if (m_dirty.empty())
    {
        return id;
    }
    std::ranges::sort(m_dirty, {}, &DirtyRange::first);
    const std::uint32_t maxGap = kMaxGapBytes / m_stride;
    for (const DirtyRange& range : m_dirty)
    {
        if (!m_uploading.empty())
        {
            DirtyRange& last = m_uploading.back();
            const std::uint32_t end = last.first + last.count;
            if (range.first <= end || range.first - end <= maxGap)
            {
                last.count = std::max(end, range.first + range.count) - last.first;
                continue;
            }
        }
        m_uploading.push_back(range);
    }
    m_dirty.clear();
    for (const DirtyRange& range : m_uploading)
    {
        m_uploadedBytes += std::uint64_t{range.count} * m_stride;
    }

    rendercore::RdgPassBuilder pass = graph.AddPass("UploadPersistentBuffer", rendercore::RdgPassKind::Copy);
    pass.Write(id, rendercore::RdgAccess::CopyWrite, rendercore::RdgLoad::Keep);
    pass.Execute([this, id](const rendercore::RdgPassContext& context) {
        // They do not overlap, so they need no barriers between them.
        for (const DirtyRange& range : m_uploading)
        {
            const std::size_t offset = std::size_t{range.first} * m_stride;
            context.GetCommandList().writeBuffer(&context.GetBuffer(id), m_data.data() + offset,
                                                 std::size_t{range.count} * m_stride, offset);
        }
        m_uploading.clear();
    });
    return id;
}

} // namespace reality::renderer
