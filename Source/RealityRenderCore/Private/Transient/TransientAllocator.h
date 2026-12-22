#pragma once

#include "TransientBlock.h"
#include "TransientFootprint.h"
#include "TransientKey.h"
#include "TransientPlacement.h"
#include "TransientPlacer.h"

#include <RealityRenderCore/Transient/TransientMemoryStats.h>
#include <RealityRenderCore/Transient/TransientResource.h>

#include <nvrhi/nvrhi.h>

#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

namespace reality::rendercore
{

class ITransientBackend;
struct TransientRequest;
struct TransientSettings;

// The logic of TransientResourcePool: which physical resource each request gets, and what is kept.
//
// A warm one, given the requests of a graph that it already saw, creates nothing and allocates nothing.
//
// Ownership: TransientResourcePool. The backend must outlive it.
// Threads: one at a time.
class TransientAllocator
{
public:
    explicit TransientAllocator(ITransientBackend& backend) noexcept
        : m_backend(backend)
    {
    }

    TransientAllocator(const TransientAllocator&) = delete;
    TransientAllocator& operator=(const TransientAllocator&) = delete;

    // As TransientResourcePool::Acquire.
    bool Acquire(std::span<const TransientRequest> requests, std::span<TransientResource> results,
                 const TransientSettings& settings);

    void ReleaseUnused();

    const TransientMemoryStats& GetStats() const noexcept { return m_stats; }

private:
    // What is known of the resources of one description, while aliasing.
    struct Info
    {
        TransientKey key;
        TransientFootprint footprint;
        TransientResource unbound; // The one that was measured, until it gets a place.
        std::uint64_t lastUsed = 0;
    };

    struct Heap
    {
        nvrhi::HeapHandle handle;
        RdgResourceType type = RdgResourceType::Texture;
        std::uint64_t capacity = 0;
        std::uint64_t lastUsed = 0;
    };

    // A physical resource that is kept.
    struct Entry
    {
        TransientKey key;
        TransientResource resource;
        const nvrhi::IHeap* heap = nullptr; // Null with memory of its own.
        std::uint64_t offset = 0;
        std::uint64_t byteSize = 0;
        std::uint64_t lastUsed = 0;
        std::uint32_t busyUntil = 0; // Last group that uses it in the graph of lastUsed.
    };

    bool Classify(std::span<const TransientRequest> requests, const TransientSettings& settings);
    bool AcquirePlaced(std::span<const TransientRequest> requests, std::span<TransientResource> results,
                       const TransientSettings& settings);
    bool AcquireCommitted(std::span<const TransientRequest> requests, std::span<TransientResource> results);
    void Trim(std::uint64_t retainedGraphs);
    void UpdateTotals();
    Info* FindInfo(const TransientKey& key);

    ITransientBackend& m_backend;
    std::uint64_t m_acquireCount = 0;
    std::vector<Info> m_infos;
    std::vector<Heap> m_heaps;
    std::vector<Entry> m_entries;
    TransientMemoryStats m_stats;

    // Working memory of one Acquire.
    TransientPlacer m_placer;
    std::vector<TransientKey> m_keys;          // One for each request.
    std::vector<std::uint32_t> m_placed;       // Requests that go to a heap.
    std::vector<std::uint32_t> m_committed;    // The rest.
    std::vector<TransientBlock> m_blocks;      // Of m_placed.
    std::vector<TransientPlacement> m_places;  // Of m_placed.
    std::vector<std::size_t> m_slots;          // Heaps of m_heaps that can be used, in order.
    std::vector<RdgResourceType> m_slotTypes;  // Their types, and those of the ones to create.
};

} // namespace reality::rendercore
