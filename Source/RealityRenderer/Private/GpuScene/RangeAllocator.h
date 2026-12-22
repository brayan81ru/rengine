#pragma once

#include <cstdint>
#include <map>
#include <optional>

namespace reality::renderer
{

// Ranges of consecutive elements of a buffer: which ones are free. Only the numbers: it needs no device.
//
// First fit, by position, so that the same calls always give the same ranges. Neighboring free ranges are merged.
//
// Ownership: whoever owns the buffer. Threads: one at a time.
class RangeAllocator
{
public:
    explicit RangeAllocator(std::uint32_t capacity);

    // The first element. Nothing if there is no free range that large: Grow and try again. count: not zero (asserted).
    std::optional<std::uint32_t> Allocate(std::uint32_t count);

    // A whole range, as it was allocated (asserted: it does not overlap a free one).
    void Free(std::uint32_t first, std::uint32_t count);

    // Adds free elements at the end. capacity: not smaller than the current one (asserted).
    void Grow(std::uint32_t capacity);

    std::uint32_t GetCapacity() const noexcept { return m_capacity; }
    std::uint32_t GetUsedCount() const noexcept { return m_usedCount; }

    // One more than the last used element. What a shader that goes through all of them needs.
    std::uint32_t GetEnd() const noexcept;

private:
    std::map<std::uint32_t, std::uint32_t> m_free; // Count by first element. None touches another one.
    std::uint32_t m_capacity;
    std::uint32_t m_usedCount = 0;
};

} // namespace reality::renderer
