#include <RealityRenderCore/Transient/TransientResourcePool.h>

#include "../RenderCoreLogCategories.h"
#include "TransientCVars.h"

#include <RealityCore/Assert/Assert.h>
#include <RealityCore/Log/Log.h>
#include <RealityRHI/Device/Device.h>
#include <RealityRenderCore/RDG/RdgAccessRules.h>
#include <RealityRenderCore/RDG/RdgResource.h>
#include <RealityRenderCore/Transient/TransientRequest.h>
#include <RealityRenderCore/Transient/TransientResource.h>

#include <algorithm>
#include <cstdint>
#include <exception>
#include <vector>

namespace reality::rendercore
{

namespace
{

// What, besides its description, the accesses of a resource ask of the physical one.
enum UsageBits : std::uint8_t
{
    kUav = 1 << 0,
    kRenderTarget = 1 << 1,
    kShaderResource = 1 << 2,
    kVertexBuffer = 1 << 3,
    kIndexBuffer = 1 << 4,
    kConstantBuffer = 1 << 5,
    kIndirectBuffer = 1 << 6
};

struct Key
{
    RdgResourceType type = RdgResourceType::Texture;
    RdgTextureDesc texture;
    RdgBufferDesc buffer;
    std::uint8_t usage = 0;

    bool operator==(const Key&) const = default;
};

struct Entry
{
    Key key;
    nvrhi::TextureHandle texture;
    nvrhi::BufferHandle buffer;
    std::uint64_t byteSize = 0;
    std::uint64_t lastUsed = 0;
};

Key MakeKey(const RdgResource& resource)
{
    Key key;
    key.type = resource.type;
    const auto add = [&](bool condition, UsageBits bit) {
        key.usage = static_cast<std::uint8_t>(key.usage | (condition ? bit : 0));
    };
    add(resource.HasAccess(RdgAccess::Uav), kUav);
    if (resource.type == RdgResourceType::Texture)
    {
        key.texture = resource.texture;
        add(resource.HasAccess(RdgAccess::ColorWrite) || resource.HasAccess(RdgAccess::DepthWrite) ||
                resource.HasAccess(RdgAccess::DepthRead),
            kRenderTarget);
        add(resource.HasAccess(RdgAccess::ShaderRead) || resource.HasAccess(RdgAccess::PixelShaderRead) ||
                resource.HasAccess(RdgAccess::NonPixelShaderRead),
            kShaderResource);
    }
    else
    {
        key.buffer = resource.buffer;
        add(resource.HasAccess(RdgAccess::VertexRead), kVertexBuffer);
        add(resource.HasAccess(RdgAccess::IndexRead), kIndexBuffer);
        add(resource.HasAccess(RdgAccess::ConstantRead), kConstantBuffer);
        add(resource.HasAccess(RdgAccess::IndirectRead), kIndirectBuffer);
    }
    return key;
}

// The resource starts at RdgAccessRules::kDiscardedState in each graph, so without keepInitialState.
bool Create(nvrhi::IDevice& device, const char* name, Entry& entry)
{
    const Key& key = entry.key;
    if (key.type == RdgResourceType::Texture)
    {
        nvrhi::TextureDesc desc;
        desc.width = key.texture.width;
        desc.height = key.texture.height;
        desc.depth = key.texture.depth;
        desc.arraySize = key.texture.arraySize;
        desc.mipLevels = key.texture.mipLevels;
        desc.sampleCount = key.texture.sampleCount;
        desc.format = key.texture.format;
        desc.dimension = key.texture.dimension;
        desc.isTypeless = key.texture.isTypeless;
        desc.isShaderResource = (key.usage & kShaderResource) != 0;
        desc.isRenderTarget = (key.usage & kRenderTarget) != 0;
        desc.isUAV = (key.usage & kUav) != 0;
        desc.debugName = name;
        entry.texture = device.createTexture(desc);
        if (!entry.texture)
        {
            return false;
        }
        entry.byteSize = device.getTextureMemoryRequirements(entry.texture).size;
        return true;
    }

    nvrhi::BufferDesc desc;
    desc.byteSize = key.buffer.byteSize;
    desc.structStride = key.buffer.structStride;
    desc.format = key.buffer.format;
    desc.canHaveTypedViews = key.buffer.format != nvrhi::Format::UNKNOWN;
    desc.canHaveRawViews = key.buffer.hasRawViews;
    desc.canHaveUAVs = (key.usage & kUav) != 0;
    desc.isVertexBuffer = (key.usage & kVertexBuffer) != 0;
    desc.isIndexBuffer = (key.usage & kIndexBuffer) != 0;
    desc.isConstantBuffer = (key.usage & kConstantBuffer) != 0;
    desc.isDrawIndirectArgs = (key.usage & kIndirectBuffer) != 0;
    desc.debugName = name;
    entry.buffer = device.createBuffer(desc);
    if (!entry.buffer)
    {
        return false;
    }
    entry.byteSize = device.getBufferMemoryRequirements(entry.buffer).size;
    return true;
}

} // namespace

struct TransientResourcePool::Impl
{
    explicit Impl(rhi::Device& usedDevice)
        : device(usedDevice)
    {
    }

    rhi::Device& device;
    std::vector<Entry> entries;
    std::uint64_t acquireCount = 0;
    TransientMemoryStats stats;

    void UpdateAllocatedBytes()
    {
        stats.allocatedBytes = 0;
        for (const Entry& entry : entries)
        {
            stats.allocatedBytes += entry.byteSize;
        }
    }
};

TransientResourcePool::TransientResourcePool(rhi::Device& device)
    : m_impl(std::make_unique<Impl>(device))
{
}

TransientResourcePool::~TransientResourcePool() = default;

// Each request gets a resource with memory of its own. Aliasing is ticket 3.3.
bool TransientResourcePool::Acquire(std::span<const TransientRequest> requests,
                                    std::span<TransientResource> results)
{
    REALITY_ASSERT(requests.size() == results.size());
    Impl& impl = *m_impl;
    const std::uint64_t acquire = ++impl.acquireCount;
    impl.stats.requestedBytes = 0;
    impl.stats.usedBytes = 0;
    impl.stats.resourceCount = static_cast<std::uint32_t>(requests.size());

    bool succeeded = true;
    for (std::size_t i = 0; i < requests.size() && succeeded; ++i)
    {
        const RdgResource& resource = *requests[i].resource;
        const Key key = MakeKey(resource);
        auto entry = std::find_if(impl.entries.begin(), impl.entries.end(), [&](const Entry& candidate) {
            return candidate.lastUsed != acquire && candidate.key == key;
        });
        if (entry == impl.entries.end())
        {
            Entry created;
            created.key = key;
            try
            {
                succeeded = Create(impl.device.GetNvrhi(), resource.name, created);
            }
            catch (const std::exception& error)
            {
                REALITY_LOG(LogRenderCore, Error, "RDG: {}", error.what());
                succeeded = false;
            }
            if (!succeeded)
            {
                REALITY_LOG(LogRenderCore, Error, "RDG: no memory for transient resource '{}'", resource.name);
                break;
            }
            impl.entries.push_back(std::move(created));
            entry = impl.entries.end() - 1;
        }
        entry->lastUsed = acquire;
        results[i] = TransientResource{entry->texture, entry->buffer, false};
        impl.stats.requestedBytes += entry->byteSize;
        impl.stats.usedBytes += entry->byteSize;
    }

    const std::uint64_t retained = GetTransientRetainedGraphs();
    std::erase_if(impl.entries,
                  [&](const Entry& entry) { return acquire - entry.lastUsed > retained; });
    impl.UpdateAllocatedBytes();
    return succeeded;
}

void TransientResourcePool::ReleaseUnused()
{
    m_impl->entries.clear();
    m_impl->UpdateAllocatedBytes();
}

const TransientMemoryStats& TransientResourcePool::GetStats() const noexcept
{
    return m_impl->stats;
}

} // namespace reality::rendercore
