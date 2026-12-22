#include "GpuScene/RangeAllocator.h"

#include <RealityCore/Assert/Assert.h>

#include <iterator>

namespace reality::renderer
{

RangeAllocator::RangeAllocator(std::uint32_t capacity)
    : m_capacity(capacity)
{
    if (capacity != 0)
    {
        m_free.emplace(0u, capacity);
    }
}

std::optional<std::uint32_t> RangeAllocator::Allocate(std::uint32_t count)
{
    REALITY_ASSERT(count != 0);
    if (count == 0)
    {
        return std::nullopt;
    }
    for (auto range = m_free.begin(); range != m_free.end(); ++range)
    {
        const auto [first, freeCount] = *range;
        if (freeCount < count)
        {
            continue;
        }
        m_free.erase(range);
        if (freeCount != count)
        {
            m_free.emplace(first + count, freeCount - count);
        }
        m_usedCount += count;
        return first;
    }
    return std::nullopt;
}

void RangeAllocator::Free(std::uint32_t first, std::uint32_t count)
{
    const auto next = m_free.lower_bound(first);
    const auto previous = next != m_free.begin() ? std::prev(next) : m_free.end();
    const bool isPreviousFree = previous != m_free.end() && previous->first + previous->second > first;
    const bool isValid = count != 0 && count <= m_usedCount && first < m_capacity && count <= m_capacity - first
        && (next == m_free.end() || first + count <= next->first) && !isPreviousFree;
    REALITY_ASSERT_MSG(isValid, "Not a range that was allocated");
    if (!isValid)
    {
        return;
    }

    m_usedCount -= count;
    std::uint32_t mergedCount = count;
    if (next != m_free.end() && next->first == first + count)
    {
        mergedCount += next->second;
        m_free.erase(next);
    }
    if (previous != m_free.end() && previous->first + previous->second == first)
    {
        previous->second += mergedCount;
        return;
    }
    m_free.emplace(first, mergedCount);
}

void RangeAllocator::Grow(std::uint32_t capacity)
{
    REALITY_ASSERT(capacity >= m_capacity);
    if (capacity <= m_capacity)
    {
        return;
    }
    const std::uint32_t end = GetEnd();
    if (end != m_capacity)
    {
        m_free.erase(end); // The last free range: it gets larger.
    }
    m_free.emplace(end, capacity - end);
    m_capacity = capacity;
}

std::uint32_t RangeAllocator::GetEnd() const noexcept
{
    if (m_free.empty())
    {
        return m_capacity;
    }
    const auto& [first, count] = *m_free.rbegin();
    return first + count == m_capacity ? first : m_capacity;
}

} // namespace reality::renderer
