#pragma once

#include <cstdint>

namespace reality::rendercore
{

// Groups between which a resource holds something, both included. Two transient resources may share memory
// only if their lifetimes do not overlap. It counts groups and not passes because inside of a render pass
// there can be no barrier between one and the other.
struct RdgLifetime
{
    static constexpr std::uint32_t kUnused = 0xFFFFFFFF;

    std::uint32_t firstGroup = kUnused; // kUnused if no surviving pass uses it: it gets no memory.
    std::uint32_t lastGroup = kUnused;

    bool IsUsed() const noexcept { return firstGroup != kUnused; }

    bool Overlaps(const RdgLifetime& other) const noexcept
    {
        return IsUsed() && other.IsUsed() && firstGroup <= other.lastGroup && other.firstGroup <= lastGroup;
    }

    bool operator==(const RdgLifetime&) const = default;
};

} // namespace reality::rendercore
