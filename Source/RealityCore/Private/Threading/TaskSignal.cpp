#include "TaskSignal.h"

namespace reality::core
{

std::uint64_t TaskSignal::GetEpoch() noexcept
{
    const std::lock_guard lock(m_mutex);
    return m_epoch;
}

void TaskSignal::NotifyWork(TaskPriority priority) noexcept
{
    const std::lock_guard lock(m_mutex);
    ++m_epoch;
    m_generalWorkers.notify_one();
    if (priority == TaskPriority::Normal)
    {
        m_reservedWorkers.notify_one();
    }
    if (m_waiterCount > 0)
    {
        m_waiters.notify_all();
    }
}

void TaskSignal::NotifyCompletion(const std::atomic<std::size_t>& pendingTasks) noexcept
{
    const std::lock_guard lock(m_mutex);
    ++m_epoch;
    if (m_waiterCount > 0)
    {
        m_waiters.notify_all();
    }
    if (m_isStopping && pendingTasks.load() == 0)
    {
        WakeAllWorkers();
    }
}

void TaskSignal::Stop() noexcept
{
    const std::lock_guard lock(m_mutex);
    m_isStopping = true;
    WakeAllWorkers();
}

bool TaskSignal::SleepWorker(std::uint64_t seenEpoch, bool isReserved,
                             const std::atomic<std::size_t>& pendingTasks) noexcept
{
    std::unique_lock lock(m_mutex);
    std::condition_variable& condition = isReserved ? m_reservedWorkers : m_generalWorkers;
    const auto mustExit = [&] { return m_isStopping && pendingTasks.load() == 0; };
    condition.wait(lock, [&] { return m_epoch != seenEpoch || mustExit(); });
    return !mustExit();
}

void TaskSignal::SleepWaiter(std::uint64_t seenEpoch) noexcept
{
    std::unique_lock lock(m_mutex);
    ++m_waiterCount;
    m_waiters.wait(lock, [&] { return m_epoch != seenEpoch; });
    --m_waiterCount;
}

void TaskSignal::WakeAllWorkers() noexcept
{
    m_generalWorkers.notify_all();
    m_reservedWorkers.notify_all();
}

} // namespace reality::core
