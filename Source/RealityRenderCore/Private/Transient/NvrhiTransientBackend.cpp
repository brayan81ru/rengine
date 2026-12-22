#include "NvrhiTransientBackend.h"

#include "../RenderCoreLogCategories.h"
#include "TransientFootprint.h"
#include "TransientKey.h"

#include <RealityCore/Log/Log.h>
#include <RealityRHI/Device/Device.h>
#include <RealityRHI/Resources/HeapSupport.h>
#include <RealityRenderCore/Transient/TransientResource.h>

#include <cstdint>
#include <exception>

namespace reality::rendercore
{

namespace
{

bool Create(nvrhi::IDevice& device, const TransientKey& key, const char* name, bool isVirtual,
            TransientResource& resource)
{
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
        desc.isShaderResource = (key.usage & TransientKey::kShaderResource) != 0;
        desc.isRenderTarget = (key.usage & TransientKey::kRenderTarget) != 0;
        desc.isUAV = (key.usage & TransientKey::kUav) != 0;
        desc.isVirtual = isVirtual;
        desc.debugName = name;
        resource.texture = device.createTexture(desc);
        return resource.texture != nullptr;
    }

    nvrhi::BufferDesc desc;
    desc.byteSize = key.buffer.byteSize;
    desc.structStride = key.buffer.structStride;
    desc.format = key.buffer.format;
    desc.canHaveTypedViews = key.buffer.format != nvrhi::Format::UNKNOWN;
    desc.canHaveRawViews = key.buffer.hasRawViews;
    desc.canHaveUAVs = (key.usage & TransientKey::kUav) != 0;
    desc.isVertexBuffer = (key.usage & TransientKey::kVertexBuffer) != 0;
    desc.isIndexBuffer = (key.usage & TransientKey::kIndexBuffer) != 0;
    desc.isConstantBuffer = (key.usage & TransientKey::kConstantBuffer) != 0;
    desc.isDrawIndirectArgs = (key.usage & TransientKey::kIndirectBuffer) != 0;
    desc.isVirtual = isVirtual;
    desc.debugName = name;
    resource.buffer = device.createBuffer(desc);
    return resource.buffer != nullptr;
}

nvrhi::MemoryRequirements GetRequirements(nvrhi::IDevice& device, const TransientResource& resource)
{
    return resource.texture ? device.getTextureMemoryRequirements(resource.texture)
                            : device.getBufferMemoryRequirements(resource.buffer);
}

// NVRHI throws what vulkan.hpp throws, such as out of memory.
template <typename Function>
bool Guard(Function&& function)
{
    try
    {
        return function();
    }
    catch (const std::exception& error)
    {
        REALITY_LOG(LogRenderCore, Error, "RDG: {}", error.what());
        return false;
    }
}

} // namespace

bool NvrhiTransientBackend::CreateVirtual(const TransientKey& key, const char* name, TransientResource& resource,
                                          TransientFootprint& footprint)
{
    return Guard([&] {
        if (!Create(m_device.GetNvrhi(), key, name, true, resource))
        {
            return false;
        }
        const nvrhi::MemoryRequirements requirements = GetRequirements(m_device.GetNvrhi(), resource);
        footprint.size = requirements.size;
        footprint.alignment = requirements.alignment;
        footprint.canPlace = resource.texture ? rhi::HeapSupport::CanBind(m_device, *resource.texture)
                                              : rhi::HeapSupport::CanBind(m_device, *resource.buffer);
        return true;
    });
}

bool NvrhiTransientBackend::CreateCommitted(const TransientKey& key, const char* name,
                                            TransientResource& resource, std::uint64_t& byteSize)
{
    return Guard([&] {
        if (!Create(m_device.GetNvrhi(), key, name, false, resource))
        {
            return false;
        }
        byteSize = GetRequirements(m_device.GetNvrhi(), resource).size;
        return true;
    });
}

nvrhi::HeapHandle NvrhiTransientBackend::CreateHeap(std::uint64_t capacity)
{
    nvrhi::HeapHandle heap;
    static_cast<void>(Guard([&] {
        nvrhi::HeapDesc desc;
        desc.capacity = capacity;
        desc.type = nvrhi::HeapType::DeviceLocal;
        desc.debugName = "RDG transient heap";
        heap = m_device.GetNvrhi().createHeap(desc);
        return heap != nullptr;
    }));
    return heap;
}

bool NvrhiTransientBackend::Bind(const TransientResource& resource, nvrhi::IHeap& heap, std::uint64_t offset)
{
    return Guard([&] {
        return resource.texture ? m_device.GetNvrhi().bindTextureMemory(resource.texture, &heap, offset)
                                : m_device.GetNvrhi().bindBufferMemory(resource.buffer, &heap, offset);
    });
}

} // namespace reality::rendercore
