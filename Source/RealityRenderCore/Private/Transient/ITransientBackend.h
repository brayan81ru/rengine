#pragma once

#include <nvrhi/nvrhi.h>

#include <cstdint>

namespace reality::rendercore
{

struct TransientFootprint;
struct TransientKey;
struct TransientResource;

// Creates the GPU objects of a TransientAllocator, which this way can be tested without a GPU.
//
// Errors are returned, never thrown. Names are only for debugging.
class ITransientBackend
{
public:
    virtual ~ITransientBackend() = default;

    // A resource without memory: the handle of its type and what it needs.
    virtual bool CreateVirtual(const TransientKey& key, const char* name, TransientResource& resource,
                               TransientFootprint& footprint) = 0;

    // A resource with memory of its own, and the size of it.
    virtual bool CreateCommitted(const TransientKey& key, const char* name, TransientResource& resource,
                                 std::uint64_t& byteSize) = 0;

    // In device memory. Null if there is none.
    virtual nvrhi::HeapHandle CreateHeap(std::uint64_t capacity) = 0;

    // resource: from CreateVirtual, not bound yet.
    virtual bool Bind(const TransientResource& resource, nvrhi::IHeap& heap, std::uint64_t offset) = 0;
};

} // namespace reality::rendercore
