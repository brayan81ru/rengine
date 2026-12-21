#pragma once

#include <cstdint>

namespace reality::core
{

// Identifies a submitted task. A default one is null and counts as completed.
//
// Ownership: none. It does not keep the task alive, and dropping it does not cancel the task.
// Lifetime: remains valid after the task ends, when it reports completion, but must not be used
// with another ThreadPool nor after its own is destroyed.
// Threads: a value type; copies may be used from any thread.
class TaskHandle
{
public:
    constexpr TaskHandle() noexcept = default;

    constexpr bool IsNull() const noexcept { return m_generation == 0; }

    friend constexpr bool operator==(const TaskHandle&, const TaskHandle&) noexcept = default;

private:
    friend class TaskGraph;
    friend class ThreadPool;

    constexpr TaskHandle(std::uint32_t index, std::uint32_t generation) noexcept
        : m_index(index)
        , m_generation(generation)
    {
    }

    std::uint32_t m_index = 0; // Slot, reused by later tasks.
    std::uint32_t m_generation = 0; // Use of the slot. Zero is never assigned.
};

} // namespace reality::core
