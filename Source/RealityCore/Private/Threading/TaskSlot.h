#pragma once

#include "TaskId.h"

#include <RealityCore/Threading/TaskFunction.h>
#include <RealityCore/Threading/TaskPriority.h>

#include <atomic>
#include <cstddef>
#include <cstdint>

namespace reality::core
{

class TaskQueue;
struct TaskEdge;

inline constexpr std::size_t kTaskPriorityCount = 2;

// Record of one task. It is reused by later tasks and lives as long as its TaskGraph, so that a
// stale pointer or handle can always read the generation.
struct TaskSlot
{
    TaskFunction m_function;
    std::atomic<std::uint32_t> m_generation{1}; // Changes when the task completes. Never zero.
    std::uint32_t m_index = 0;
    TaskPriority m_priority = TaskPriority::Normal;

    // Guarded by the graph.
    TaskId m_submitter; // The task that submitted this one, if any.
    TaskEdge* m_dependencies = nullptr; // Pending ones only: empty once the task is ready.
    TaskEdge* m_dependents = nullptr;
    std::uint64_t m_visit = 0; // Last search of the graph that reached the slot.
    TaskSlot* m_nextToVisit = nullptr;

    // Links of the one list that holds the slot: free, ready or queued.
    TaskSlot* m_previous = nullptr;
    TaskSlot* m_next = nullptr;
    std::atomic<TaskQueue*> m_queue{nullptr}; // Set while queued.
};

} // namespace reality::core
