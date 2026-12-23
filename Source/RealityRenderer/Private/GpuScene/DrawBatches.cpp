#include "GpuScene/DrawBatches.h"

#include <RealityCore/Assert/Assert.h>

#include <cstddef>
#include <limits>

namespace reality::renderer
{

std::uint32_t DrawBatches::Add(const DrawBatchKey& key)
{
    m_isChanged = true;
    const auto [entry, isNew] = m_ids.try_emplace(SortKey(key.GetBucket(), key.firstIndex, key.indexCount), 0u);
    if (isNew)
    {
        if (m_freeIds.empty())
        {
            entry->second = static_cast<std::uint32_t>(m_batches.size());
            m_batches.emplace_back();
        }
        else
        {
            entry->second = m_freeIds.back();
            m_freeIds.pop_back();
        }
        m_batches[entry->second] = {key, 0};
    }
    ++m_batches[entry->second].useCount;
    return entry->second;
}

void DrawBatches::Remove(std::uint32_t batch)
{
    const bool isValid = batch < m_batches.size() && m_batches[batch].useCount != 0;
    REALITY_ASSERT(isValid);
    if (!isValid)
    {
        return;
    }
    m_isChanged = true;
    Batch& removed = m_batches[batch];
    --removed.useCount;
    if (removed.useCount == 0)
    {
        m_ids.erase(SortKey(removed.key.GetBucket(), removed.key.firstIndex, removed.key.indexCount));
        m_freeIds.push_back(batch);
    }
}

bool DrawBatches::Update()
{
    if (!m_isChanged)
    {
        return false;
    }
    m_isChanged = false;
    m_commands.clear();
    m_commandIndices.resize(m_batches.size());
    m_bucketRanges.clear();
    std::uint32_t visibleCapacity = 0;
    for (const auto& [key, id] : m_ids) // Already in order.
    {
        const Batch& batch = m_batches[id];
        const auto index = static_cast<std::uint32_t>(m_commands.size());
        const std::uint32_t bucket = batch.key.GetBucket();
        if (bucket >= m_bucketRanges.size())
        {
            m_bucketRanges.resize(std::size_t{bucket} + 1);
        }
        Range& range = m_bucketRanges[bucket];
        if (range.count == 0)
        {
            range.first = index;
        }
        ++range.count;
        m_commandIndices[id] = index;
        m_commands.push_back(nvrhi::DrawIndexedIndirectArguments()
                                 .setIndexCount(batch.key.indexCount)
                                 .setInstanceCount(0)
                                 .setStartIndexLocation(batch.key.firstIndex)
                                 .setStartInstanceLocation(visibleCapacity));
        REALITY_ASSERT(batch.useCount <= std::numeric_limits<std::uint32_t>::max() - visibleCapacity);
        visibleCapacity += batch.useCount;
    }
    m_visibleCapacity = visibleCapacity;
    return true;
}

} // namespace reality::renderer
