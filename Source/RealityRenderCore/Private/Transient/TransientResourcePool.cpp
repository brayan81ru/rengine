#include <RealityRenderCore/Transient/TransientResourcePool.h>

#include "../RenderCoreLogCategories.h"
#include "NvrhiTransientBackend.h"
#include "TransientAllocator.h"
#include "TransientCVars.h"
#include "TransientSettings.h"

#include <RealityCore/Log/Log.h>
#include <RealityRenderCore/Transient/TransientRequest.h>
#include <RealityRenderCore/Transient/TransientResource.h>

#include <cstdint>

namespace reality::rendercore
{

struct TransientResourcePool::Impl
{
    explicit Impl(rhi::Device& device)
        : backend(device)
    {
    }

    NvrhiTransientBackend backend;
    TransientAllocator allocator{backend};
    std::uint64_t loggedBytes = 0; // allocatedBytes of the last line in the log.

    // Only when the memory changes, so not in every frame.
    void LogStats()
    {
        const TransientMemoryStats& stats = allocator.GetStats();
        if (stats.allocatedBytes == loggedBytes)
        {
            return;
        }
        loggedBytes = stats.allocatedBytes;
        constexpr double kMiB = 1024.0 * 1024.0;
        REALITY_LOG(LogRenderCore, Info,
                    "RDG transient VRAM: {:.2f} MiB allocated ({} heaps); last graph: {} resources, {:.2f} MiB "
                    "used of {:.2f} MiB requested",
                    static_cast<double>(stats.allocatedBytes) / kMiB, stats.heapCount, stats.resourceCount,
                    static_cast<double>(stats.usedBytes) / kMiB,
                    static_cast<double>(stats.requestedBytes) / kMiB);
    }
};

TransientResourcePool::TransientResourcePool(rhi::Device& device)
    : m_impl(std::make_unique<Impl>(device))
{
}

TransientResourcePool::~TransientResourcePool() = default;

bool TransientResourcePool::Acquire(std::span<const TransientRequest> requests,
                                    std::span<TransientResource> results)
{
    const bool succeeded = m_impl->allocator.Acquire(requests, results, GetTransientSettings());
    m_impl->LogStats();
    return succeeded;
}

void TransientResourcePool::ReleaseUnused()
{
    m_impl->allocator.ReleaseUnused();
    m_impl->LogStats();
}

const TransientMemoryStats& TransientResourcePool::GetStats() const noexcept
{
    return m_impl->allocator.GetStats();
}

} // namespace reality::rendercore
