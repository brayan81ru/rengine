#pragma once

#include "TaskSlot.h"

#include <RealityCore/Threading/TaskPriority.h>

#include <cstdint>
#include <mutex>

namespace reality::core
{

// Ready tasks of one worker, or of all the other threads, one list per priority. The owner takes
// the newest, which keeps nested work shallow; everyone else takes the oldest.
//
// Ownership: none. It links slots of a TaskGraph, so it never allocates.
// Threads: safe from any thread.
class TaskQueue
{
public:
    TaskQueue() = default;

    TaskQueue(const TaskQueue&) = delete;
    TaskQueue& operator=(const TaskQueue&) = delete;

    void Push(TaskSlot& slot) noexcept;

    [[nodiscard]] TaskSlot* PopNewest(TaskPriority priority) noexcept;
    [[nodiscard]] TaskSlot* PopOldest(TaskPriority priority) noexcept;

    // Takes a specific task, if it is still the given use of the slot and is queued here.
    [[nodiscard]] bool Remove(TaskSlot& slot, std::uint32_t generation) noexcept;

private:
    struct List
    {
        TaskSlot* m_oldest = nullptr;
        TaskSlot* m_newest = nullptr;
    };

    void Unlink(TaskSlot& slot) noexcept; // Requires m_mutex.

    std::mutex m_mutex;
    List m_lists[kTaskPriorityCount];
};

} // namespace reality::core
