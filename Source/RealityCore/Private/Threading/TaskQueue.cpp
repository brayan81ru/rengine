#include "TaskQueue.h"

#include <cstddef>

namespace reality::core
{

void TaskQueue::Push(TaskSlot& slot) noexcept
{
    const std::lock_guard lock(m_mutex);
    List& list = m_lists[static_cast<std::size_t>(slot.m_priority)];
    slot.m_previous = list.m_newest;
    slot.m_next = nullptr;
    if (list.m_newest != nullptr)
    {
        list.m_newest->m_next = &slot;
    }
    else
    {
        list.m_oldest = &slot;
    }
    list.m_newest = &slot;
    slot.m_queue.store(this, std::memory_order_release);
}

TaskSlot* TaskQueue::PopNewest(TaskPriority priority) noexcept
{
    const std::lock_guard lock(m_mutex);
    TaskSlot* const slot = m_lists[static_cast<std::size_t>(priority)].m_newest;
    if (slot != nullptr)
    {
        Unlink(*slot);
    }
    return slot;
}

TaskSlot* TaskQueue::PopOldest(TaskPriority priority) noexcept
{
    const std::lock_guard lock(m_mutex);
    TaskSlot* const slot = m_lists[static_cast<std::size_t>(priority)].m_oldest;
    if (slot != nullptr)
    {
        Unlink(*slot);
    }
    return slot;
}

bool TaskQueue::Remove(TaskSlot& slot, std::uint32_t generation) noexcept
{
    const std::lock_guard lock(m_mutex);
    // A queued task cannot complete, so both checks hold for as long as the lock does.
    if (slot.m_queue.load(std::memory_order_acquire) != this
        || slot.m_generation.load(std::memory_order_acquire) != generation)
    {
        return false;
    }
    Unlink(slot);
    return true;
}

void TaskQueue::Unlink(TaskSlot& slot) noexcept
{
    List& list = m_lists[static_cast<std::size_t>(slot.m_priority)];
    (slot.m_previous != nullptr ? slot.m_previous->m_next : list.m_oldest) = slot.m_next;
    (slot.m_next != nullptr ? slot.m_next->m_previous : list.m_newest) = slot.m_previous;
    slot.m_previous = nullptr;
    slot.m_next = nullptr;
    slot.m_queue.store(nullptr, std::memory_order_release);
}

} // namespace reality::core
