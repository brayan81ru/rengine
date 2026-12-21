#pragma once

#include <RealityCore/Threading/TaskPriority.h>

#include <atomic>
#include <condition_variable>
#include <cstddef>
#include <cstdint>
#include <mutex>

namespace reality::core
{

// Puts idle threads to sleep without losing wakeups. A thread reads the epoch, looks for work and
// sleeps only while the epoch is still the one it read; every change to the queues or to a task's
// completion is published before the epoch advances.
//
// Threads: safe from any thread.
class TaskSignal
{
public:
    TaskSignal() = default;

    TaskSignal(const TaskSignal&) = delete;
    TaskSignal& operator=(const TaskSignal&) = delete;

    std::uint64_t GetEpoch() noexcept;

    // Call after queueing a task.
    void NotifyWork(TaskPriority priority) noexcept;

    // Call after completing a task and decreasing the pending count.
    void NotifyCompletion(const std::atomic<std::size_t>& pendingTasks) noexcept;

    // From now on, workers leave once nothing is pending.
    void Stop() noexcept;

    // Returns false when the worker must exit. A reserved worker only takes Normal tasks.
    [[nodiscard]] bool SleepWorker(std::uint64_t seenEpoch, bool isReserved,
                                   const std::atomic<std::size_t>& pendingTasks) noexcept;

    // For threads inside ThreadPool::Wait.
    void SleepWaiter(std::uint64_t seenEpoch) noexcept;

private:
    void WakeAllWorkers() noexcept;

    std::mutex m_mutex;
    std::condition_variable m_generalWorkers;
    std::condition_variable m_reservedWorkers; // Separate, so Background work never wakes them.
    std::condition_variable m_waiters;
    std::uint64_t m_epoch = 0;
    std::size_t m_waiterCount = 0;
    bool m_isStopping = false;
};

} // namespace reality::core
