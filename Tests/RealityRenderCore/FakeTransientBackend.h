#pragma once

#include "FakeBuffer.h"
#include "FakeHeap.h"
#include "FakeTexture.h"

#include "Transient/ITransientBackend.h"
#include "Transient/TransientFootprint.h"
#include "Transient/TransientKey.h"

#include <RealityRenderCore/Transient/TransientResource.h>

#include <cstddef>
#include <cstdint>
#include <memory>
#include <vector>

// Sizes are the width of a texture or the byteSize of a buffer, so that tests choose them.
class FakeTransientBackend final : public reality::rendercore::ITransientBackend
{
public:
    struct Binding
    {
        const nvrhi::IHeap* heap = nullptr;
        std::uint64_t offset = 0;
        const void* resource = nullptr;
    };

    bool CreateVirtual(const reality::rendercore::TransientKey& key, const char*,
                       reality::rendercore::TransientResource& resource,
                       reality::rendercore::TransientFootprint& footprint) override
    {
        ++virtualCount;
        Make(key, resource);
        footprint = {SizeOf(key), alignment, canPlace};
        return true;
    }

    bool CreateCommitted(const reality::rendercore::TransientKey& key, const char*,
                         reality::rendercore::TransientResource& resource, std::uint64_t& byteSize) override
    {
        ++committedCount;
        Make(key, resource);
        byteSize = SizeOf(key);
        return true;
    }

    nvrhi::HeapHandle CreateHeap(std::uint64_t capacity) override
    {
        if (!hasMemory)
        {
            return nullptr;
        }
        m_heaps.push_back(std::make_unique<FakeHeap>(capacity));
        return nvrhi::HeapHandle(m_heaps.back().get());
    }

    bool Bind(const reality::rendercore::TransientResource& resource, nvrhi::IHeap& heap,
              std::uint64_t offset) override
    {
        const void* const object = resource.texture ? static_cast<const void*>(resource.texture.Get())
                                                    : static_cast<const void*>(resource.buffer.Get());
        bindings.push_back({&heap, offset, object});
        return true;
    }

    std::size_t GetHeapCount() const { return m_heaps.size(); }

    std::uint64_t alignment = 1;
    bool canPlace = true;
    bool hasMemory = true;
    int virtualCount = 0;
    int committedCount = 0;
    std::vector<Binding> bindings;

private:
    static std::uint64_t SizeOf(const reality::rendercore::TransientKey& key)
    {
        return key.type == reality::rendercore::RdgResourceType::Texture ? key.texture.width : key.buffer.byteSize;
    }

    void Make(const reality::rendercore::TransientKey& key, reality::rendercore::TransientResource& resource)
    {
        if (key.type == reality::rendercore::RdgResourceType::Texture)
        {
            m_textures.push_back(std::make_unique<FakeTexture>());
            resource.texture = nvrhi::TextureHandle(m_textures.back().get());
        }
        else
        {
            m_buffers.push_back(std::make_unique<FakeBuffer>());
            resource.buffer = nvrhi::BufferHandle(m_buffers.back().get());
        }
    }

    std::vector<std::unique_ptr<FakeTexture>> m_textures;
    std::vector<std::unique_ptr<FakeBuffer>> m_buffers;
    std::vector<std::unique_ptr<FakeHeap>> m_heaps;
};
