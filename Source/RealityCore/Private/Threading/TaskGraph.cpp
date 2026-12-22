#include "TaskGraph.h"

#include <RealityCore/Assert/Assert.h>

#include <cstdint>
#include <utility>

namespace reality::core
{

TaskSubmission TaskGraph::Add(TaskFunction function, TaskPriority priority, std::span<const TaskHandle> dependencies,
                              TaskId submitter)
{
    const std::lock_guard lock(m_mutex);
    // Everything that can throw happens before the graph is modified.
    ReserveSlot();
    ReserveEdges(dependencies.size());

    TaskSlot& slot = *m_freeSlots;
    m_freeSlots = slot.m_next;
    slot.m_next = nullptr;
    slot.m_function = std::move(function);
    slot.m_priority = priority;
    slot.m_submitter = submitter;

    TaskSubmission submission;
    submission.m_handle = TaskHandle(slot.m_index, slot.m_generation.load(std::memory_order_relaxed));
    for (const TaskHandle dependency : dependencies)
    {
        TaskSlot* const source = GetSlot(dependency);
        if (source == nullptr)
        {
            continue;
        }
        submission.m_hasLessUrgentDependency |= source->m_priority > priority;

        TaskEdge& edge = *m_freeEdges;
        m_freeEdges = edge.m_next;
        --m_freeEdgeCount;
        edge.m_dependent = &slot;
        edge.m_source = source;
        edge.m_next = source->m_dependents;
        source->m_dependents = &edge;
        edge.m_previousDependency = nullptr;
        edge.m_nextDependency = slot.m_dependencies;
        if (slot.m_dependencies != nullptr)
        {
            slot.m_dependencies->m_previousDependency = &edge;
        }
        slot.m_dependencies = &edge;
    }
    if (slot.m_dependencies == nullptr)
    {
        submission.m_ready = &slot;
    }
    return submission;
}

bool TaskGraph::IsComplete(TaskHandle task) const noexcept
{
    const std::lock_guard lock(m_mutex);
    return GetSlot(task) == nullptr;
}

TaskSlot* TaskGraph::FindPending(TaskHandle task, TaskPriority& priority, TaskId& submitter) const noexcept
{
    const std::lock_guard lock(m_mutex);
    TaskSlot* const slot = GetSlot(task);
    if (slot != nullptr)
    {
        priority = slot->m_priority;
        submitter = slot->m_submitter;
    }
    return slot;
}

TaskSlot* TaskGraph::FindQueuedRequirement(TaskHandle task, std::uint32_t& generation) noexcept
{
    const std::lock_guard lock(m_mutex);
    TaskSlot* toVisit = GetSlot(task);
    if (toVisit == nullptr)
    {
        return nullptr;
    }
    // Depth first over the pending dependencies, with the stack linked through the slots.
    const std::uint64_t visit = ++m_visitCount;
    toVisit->m_visit = visit;
    toVisit->m_nextToVisit = nullptr;
    while (toVisit != nullptr)
    {
        TaskSlot& slot = *toVisit;
        toVisit = slot.m_nextToVisit;
        // Only tasks without pending dependencies are ever queued.
        if (slot.m_queue.load(std::memory_order_acquire) != nullptr)
        {
            generation = slot.m_generation.load(std::memory_order_relaxed);
            return &slot;
        }
        for (const TaskEdge* edge = slot.m_dependencies; edge != nullptr; edge = edge->m_nextDependency)
        {
            TaskSlot& source = *edge->m_source;
            if (source.m_visit != visit)
            {
                source.m_visit = visit;
                source.m_nextToVisit = toVisit;
                toVisit = &source;
            }
        }
    }
    return nullptr;
}

TaskSlot* TaskGraph::Complete(TaskSlot& slot) noexcept
{
    const std::lock_guard lock(m_mutex);
    std::uint32_t generation = slot.m_generation.load(std::memory_order_relaxed) + 1;
    if (generation == 0)
    {
        generation = 1; // Zero means a null handle.
    }
    slot.m_generation.store(generation, std::memory_order_release);

    TaskSlot* ready = nullptr;
    TaskEdge* edge = std::exchange(slot.m_dependents, nullptr);
    while (edge != nullptr)
    {
        TaskEdge* const next = edge->m_next;
        TaskSlot* const dependent = edge->m_dependent;
        (edge->m_previousDependency != nullptr ? edge->m_previousDependency->m_nextDependency
                                               : dependent->m_dependencies) = edge->m_nextDependency;
        if (edge->m_nextDependency != nullptr)
        {
            edge->m_nextDependency->m_previousDependency = edge->m_previousDependency;
        }
        if (dependent->m_dependencies == nullptr)
        {
            dependent->m_next = ready;
            ready = dependent;
        }
        edge->m_next = m_freeEdges;
        m_freeEdges = edge;
        ++m_freeEdgeCount;
        edge = next;
    }

    slot.m_next = m_freeSlots;
    m_freeSlots = &slot;
    return ready;
}

TaskSlot* TaskGraph::GetSlot(TaskHandle task) const noexcept
{
    if (task.IsNull())
    {
        return nullptr;
    }
    const std::size_t chunk = task.m_index / kChunkSize;
    REALITY_ASSERT_MSG(chunk < m_slotChunks.size(), "handle of another ThreadPool");
    if (chunk >= m_slotChunks.size())
    {
        return nullptr;
    }
    TaskSlot& slot = m_slotChunks[chunk][task.m_index % kChunkSize];
    return slot.m_generation.load(std::memory_order_relaxed) == task.m_generation ? &slot : nullptr;
}

void TaskGraph::ReserveSlot()
{
    if (m_freeSlots != nullptr)
    {
        return;
    }
    const std::size_t base = m_slotChunks.size() * kChunkSize;
    m_slotChunks.push_back(std::make_unique<TaskSlot[]>(kChunkSize));
    TaskSlot* const chunk = m_slotChunks.back().get();
    for (std::size_t i = kChunkSize; i > 0; --i)
    {
        chunk[i - 1].m_index = static_cast<std::uint32_t>(base + i - 1);
        chunk[i - 1].m_next = m_freeSlots;
        m_freeSlots = &chunk[i - 1];
    }
}

void TaskGraph::ReserveEdges(std::size_t count)
{
    while (m_freeEdgeCount < count)
    {
        m_edgeChunks.push_back(std::make_unique<TaskEdge[]>(kChunkSize));
        TaskEdge* const chunk = m_edgeChunks.back().get();
        for (std::size_t i = 0; i < kChunkSize; ++i)
        {
            chunk[i].m_next = m_freeEdges;
            m_freeEdges = &chunk[i];
        }
        m_freeEdgeCount += kChunkSize;
    }
}

} // namespace reality::core
