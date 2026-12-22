#pragma once

#include <cstdint>

namespace reality::core
{

struct TaskSlot;

// One use of a slot. Unlike a TaskHandle, it also tells apart tasks of different pools. A default
// one stands for no task.
struct TaskId
{
    const TaskSlot* m_slot = nullptr;
    std::uint32_t m_generation = 0;

    friend constexpr bool operator==(const TaskId&, const TaskId&) noexcept = default;
};

} // namespace reality::core
