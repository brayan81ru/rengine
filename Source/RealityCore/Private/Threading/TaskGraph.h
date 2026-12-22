#pragma once

#include "TaskEdge.h"
#include "TaskId.h"
#include "TaskSlot.h"
#include "TaskSubmission.h"

#include <RealityCore/Threading/TaskFunction.h>
#include <RealityCore/Threading/TaskHandle.h>
#include <RealityCore/Threading/TaskPriority.h>

#include <cstddef>
#include <memory>
#include <mutex>
#include <span>
#include <vector>

namespace reality::core
{

// Task records and the dependencies between them.
//
// Ownership: owns every slot and edge. Storage grows by chunks, never shrinks and never moves,
// so that nothing is allocated once the peak has been reached.
// Threads: safe from any thread.
class TaskGraph
{
public:
    TaskGraph() = default;

    TaskGraph(const TaskGraph&) = delete;
    TaskGraph& operator=(const TaskGraph&) = delete;

    // Throws std::bad_alloc, leaving the graph unchanged.
    TaskSubmission Add(TaskFunction function, TaskPriority priority, std::span<const TaskHandle> dependencies,
                       TaskId submitter);

    bool IsComplete(TaskHandle task) const noexcept;

    // The slot of a pending task, its priority and its submitter, or nullptr if it has completed.
    TaskSlot* FindPending(TaskHandle task, TaskPriority& priority, TaskId& submitter) const noexcept;

    // A queued task that the given one needs in order to complete: itself or one of its direct or
    // indirect dependencies. nullptr if there is none. generation is that of the returned slot.
    TaskSlot* FindQueuedRequirement(TaskHandle task, std::uint32_t& generation) noexcept;

    // Marks the task completed and recycles its slot. Returns the dependents that became ready,
    // linked by m_next.
    [[nodiscard]] TaskSlot* Complete(TaskSlot& slot) noexcept;

private:
    static constexpr std::size_t kChunkSize = 256;

    TaskSlot* GetSlot(TaskHandle task) const noexcept; // Requires m_mutex.
    void ReserveSlot();
    void ReserveEdges(std::size_t count);

    mutable std::mutex m_mutex;
    std::vector<std::unique_ptr<TaskSlot[]>> m_slotChunks;
    std::vector<std::unique_ptr<TaskEdge[]>> m_edgeChunks;
    TaskSlot* m_freeSlots = nullptr;
    TaskEdge* m_freeEdges = nullptr;
    std::size_t m_freeEdgeCount = 0;
    std::uint64_t m_visitCount = 0; // Searches done, to mark the visited slots.
};

} // namespace reality::core
