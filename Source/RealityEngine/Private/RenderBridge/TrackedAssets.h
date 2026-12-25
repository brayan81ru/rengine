#pragma once

#include "TrackedAsset.h"

#include <RealityCore/Assets/AssetLoader.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <span>
#include <unordered_map>
#include <vector>

namespace reality::engine
{

// The assets of one type that are in use, in the order of their first use. Entries do not move in memory until
// they are released. Once they are all tracked, nothing here allocates.
//
// Threads: the Game Thread.
template <core::AssetView T, class Data>
class TrackedAssets
{
public:
    using Entry = TrackedAsset<T, Data>;

    // The first use starts the load. id: not zero.
    Entry& Use(core::AssetLoader& loader, core::AssetId id, std::uint64_t frame)
    {
        const auto [found, isNew] = m_entries.try_emplace(id.m_value);
        Entry& entry = found->second;
        if (isNew)
        {
            entry.id = id;
            entry.handle = loader.Load<T>(id);
            m_order.push_back(&entry);
        }
        entry.lastUsedFrame = std::max(entry.lastUsedFrame, frame);
        return entry;
    }

    // nullptr if it is not tracked.
    const Entry* Find(core::AssetId id) const
    {
        const auto found = m_entries.find(id.m_value);
        return found != m_entries.end() ? &found->second : nullptr;
    }
    Entry* Find(core::AssetId id)
    {
        const auto found = m_entries.find(id.m_value);
        return found != m_entries.end() ? &found->second : nullptr;
    }

    // Forgets those not used in the last retainedFrames frames before frame. Only those that were announced are
    // added to released.
    void Release(std::uint64_t frame, std::uint64_t retainedFrames, std::vector<core::AssetId>& released)
    {
        ReleaseIf(frame, retainedFrames, released, [](const Entry&) { return true; });
    }

    // Forgets all, or those that filter accepts.
    template <class Filter>
    void ReleaseAll(std::vector<core::AssetId>& released, const Filter& filter)
    {
        ReleaseIf(1, 0, released, filter);
    }

    // The same, only among those that filter accepts.
    template <class Filter>
    void ReleaseIf(std::uint64_t frame, std::uint64_t retainedFrames, std::vector<core::AssetId>& released,
                   const Filter& filter)
    {
        std::size_t kept = 0;
        for (Entry* const entry : m_order)
        {
            if (frame - 1 - entry->lastUsedFrame < retainedFrames || !filter(*entry))
            {
                m_order[kept++] = entry;
                continue;
            }
            const core::AssetId id = entry->id;
            if (entry->isAnnounced)
            {
                released.push_back(id);
            }
            m_entries.erase(id.m_value); // Dropping the handle cancels a load that has not started.
        }
        m_order.resize(kept);
    }

    // Until the next Use of a new one, or Release.
    std::span<Entry* const> GetAll() const noexcept { return m_order; }

private:
    std::unordered_map<std::uint64_t, Entry> m_entries; // By id.
    std::vector<Entry*> m_order; // Of m_entries, whose nodes are stable.
};

} // namespace reality::engine
