#include "TransientAllocator.h"

#include "../RenderCoreLogCategories.h"
#include "ITransientBackend.h"
#include "TransientSettings.h"

#include <RealityCore/Assert/Assert.h>
#include <RealityCore/Log/Log.h>
#include <RealityRenderCore/RDG/RdgResource.h>
#include <RealityRenderCore/Transient/TransientRequest.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <utility>

namespace reality::rendercore
{

bool TransientAllocator::Acquire(std::span<const TransientRequest> requests,
                                 std::span<TransientResource> results, const TransientSettings& settings)
{
    REALITY_ASSERT(requests.size() == results.size());
    ++m_acquireCount;
    m_stats.requestedBytes = 0;
    m_stats.usedBytes = 0;
    m_stats.resourceCount = static_cast<std::uint32_t>(requests.size());

    const bool succeeded = Classify(requests, settings) && AcquirePlaced(requests, results, settings) &&
                           AcquireCommitted(requests, results);
    Trim(settings.retainedGraphs);
    UpdateTotals();
    return succeeded;
}

void TransientAllocator::ReleaseUnused()
{
    m_entries.clear();
    m_infos.clear();
    m_heaps.clear();
    UpdateTotals();
}

TransientAllocator::Info* TransientAllocator::FindInfo(const TransientKey& key)
{
    const auto found =
        std::find_if(m_infos.begin(), m_infos.end(), [&](const Info& info) { return info.key == key; });
    return found == m_infos.end() ? nullptr : &*found;
}

// Splits the requests between heaps and own memory.
bool TransientAllocator::Classify(std::span<const TransientRequest> requests, const TransientSettings& settings)
{
    m_keys.clear();
    m_placed.clear();
    m_committed.clear();
    m_blocks.clear();
    for (std::uint32_t i = 0; i < requests.size(); ++i)
    {
        const RdgResource& resource = *requests[i].resource;
        m_keys.push_back(TransientKey::From(resource));
        if (!settings.isAliasingEnabled)
        {
            m_committed.push_back(i);
            continue;
        }
        Info* info = FindInfo(m_keys.back());
        if (info == nullptr)
        {
            Info created;
            created.key = m_keys.back();
            if (!m_backend.CreateVirtual(created.key, resource.name, created.unbound, created.footprint))
            {
                REALITY_LOG(LogRenderCore, Error, "RDG: creating transient resource '{}' failed", resource.name);
                return false;
            }
            m_infos.push_back(std::move(created));
            info = &m_infos.back();
        }
        info->lastUsed = m_acquireCount;
        if (info->footprint.canPlace && info->footprint.size <= settings.heapBytes)
        {
            m_placed.push_back(i);
            m_blocks.push_back(
                {info->footprint.size, info->footprint.alignment, requests[i].lifetime, resource.type});
        }
        else
        {
            info->unbound = {};
            m_committed.push_back(i);
        }
    }
    return true;
}

bool TransientAllocator::AcquirePlaced(std::span<const TransientRequest> requests,
                                       std::span<TransientResource> results, const TransientSettings& settings)
{
    // Heaps of another size are left to age out.
    m_slots.clear();
    m_slotTypes.clear();
    for (std::size_t i = 0; i < m_heaps.size(); ++i)
    {
        if (m_heaps[i].capacity == settings.heapBytes)
        {
            m_slots.push_back(i);
            m_slotTypes.push_back(m_heaps[i].type);
        }
    }
    m_places.resize(m_blocks.size());
    m_placer.Place(m_blocks, settings.heapBytes, m_slotTypes, m_places);

    while (m_slots.size() < m_slotTypes.size())
    {
        Heap heap;
        heap.handle = m_backend.CreateHeap(settings.heapBytes);
        if (!heap.handle)
        {
            REALITY_LOG(LogRenderCore, Error, "RDG: no memory for a transient heap of {} MiB",
                        settings.heapBytes >> 20);
            return false;
        }
        heap.type = m_slotTypes[m_slots.size()];
        heap.capacity = settings.heapBytes;
        m_slots.push_back(m_heaps.size());
        m_heaps.push_back(std::move(heap));
    }

    for (std::size_t i = 0; i < m_placed.size(); ++i)
    {
        const std::uint32_t request = m_placed[i];
        const TransientKey& key = m_keys[request];
        const TransientPlacement& place = m_places[i];
        Heap& heap = m_heaps[m_slots[place.heap]];
        heap.lastUsed = m_acquireCount;

        auto entry = std::find_if(m_entries.begin(), m_entries.end(), [&](const Entry& candidate) {
            return candidate.heap == heap.handle.Get() && candidate.offset == place.offset && candidate.key == key;
        });
        if (entry == m_entries.end())
        {
            Info& info = *FindInfo(key);
            Entry created;
            created.key = key;
            created.heap = heap.handle.Get();
            created.offset = place.offset;
            created.byteSize = info.footprint.size;
            created.resource = std::exchange(info.unbound, {});
            const char* const name = requests[request].resource->name;
            TransientFootprint footprint;
            if ((!created.resource.texture && !created.resource.buffer &&
                 !m_backend.CreateVirtual(key, name, created.resource, footprint)) ||
                !m_backend.Bind(created.resource, *heap.handle, place.offset))
            {
                REALITY_LOG(LogRenderCore, Error, "RDG: no memory for transient resource '{}'", name);
                return false;
            }
            m_entries.push_back(std::move(created));
            entry = m_entries.end() - 1;
        }
        entry->lastUsed = m_acquireCount;
        results[request] = entry->resource;
        results[request].isReusingMemory = place.isReusingMemory;
        m_stats.requestedBytes += entry->byteSize;
    }
    m_stats.usedBytes += m_placer.GetUsedBytes();
    return true;
}

// Identical resources with separate lifetimes are the same one.
bool TransientAllocator::AcquireCommitted(std::span<const TransientRequest> requests,
                                          std::span<TransientResource> results)
{
    // By first use: then the last group of each entry is enough to know whether it is free.
    std::sort(m_committed.begin(), m_committed.end(), [&](std::uint32_t a, std::uint32_t b) {
        const std::uint32_t first = requests[a].lifetime.firstGroup;
        const std::uint32_t second = requests[b].lifetime.firstGroup;
        return first != second ? first < second : a < b;
    });

    for (const std::uint32_t request : m_committed)
    {
        const TransientKey& key = m_keys[request];
        const RdgLifetime& lifetime = requests[request].lifetime;
        auto entry = std::find_if(m_entries.begin(), m_entries.end(), [&](const Entry& candidate) {
            return candidate.heap == nullptr && candidate.key == key &&
                   (candidate.lastUsed != m_acquireCount || candidate.busyUntil < lifetime.firstGroup);
        });
        if (entry == m_entries.end())
        {
            Entry created;
            created.key = key;
            const char* const name = requests[request].resource->name;
            if (!m_backend.CreateCommitted(key, name, created.resource, created.byteSize))
            {
                REALITY_LOG(LogRenderCore, Error, "RDG: no memory for transient resource '{}'", name);
                return false;
            }
            m_entries.push_back(std::move(created));
            entry = m_entries.end() - 1;
        }
        const bool isShared = entry->lastUsed == m_acquireCount;
        entry->lastUsed = m_acquireCount;
        entry->busyUntil = lifetime.lastGroup;
        results[request] = entry->resource;
        results[request].isReusingMemory = isShared;
        m_stats.requestedBytes += entry->byteSize;
        m_stats.usedBytes += isShared ? 0 : entry->byteSize;
    }
    return true;
}

// A resource in a heap is never used after it, so it does not outlive it here.
void TransientAllocator::Trim(std::uint64_t retainedGraphs)
{
    const auto isOld = [&](const auto& kept) { return m_acquireCount - kept.lastUsed > retainedGraphs; };
    std::erase_if(m_entries, isOld);
    std::erase_if(m_heaps, isOld);
    std::erase_if(m_infos, isOld);
}

void TransientAllocator::UpdateTotals()
{
    m_stats.allocatedBytes = 0;
    for (const Heap& heap : m_heaps)
    {
        m_stats.allocatedBytes += heap.capacity;
    }
    for (const Entry& entry : m_entries)
    {
        m_stats.allocatedBytes += entry.heap == nullptr ? entry.byteSize : 0;
    }
    m_stats.heapCount = static_cast<std::uint32_t>(m_heaps.size());
}

} // namespace reality::rendercore
