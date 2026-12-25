#include <RealityCore/Threading/ThreadPool.h>

#include "TaskGraph.h"
#include "TaskId.h"
#include "TaskQueue.h"
#include "TaskSignal.h"

#include <RealityCore/Assert/Assert.h>

#include <algorithm>
#include <atomic>
#include <cstddef>
#include <thread>
#include <utility>
#include <vector>

namespace reality::core
{
namespace
{

// Game, Render and Physics threads.
constexpr std::uint32_t kEngineThreadCount = 3;

// Tasks on the stack of a thread from which its Wait stops taking unrelated ones, which would
// otherwise pile up without bound. Not a CVar: it protects stacks as small as the 512 KB of a macOS
// thread, at about 2 KB per level in a debug build plus what each task uses.
constexpr std::uint32_t kMaxHelpDepth = 8;

// Set in worker threads, so that what they submit goes to their own queue.
thread_local const void* t_pool = nullptr;
thread_local std::uint32_t t_workerIndex = 0;

// The innermost task running on this thread, of any pool.
thread_local TaskId t_currentTask;

// Tasks on the stack of this thread, of any pool.
thread_local std::uint32_t t_depth = 0;

} // namespace

struct ThreadPool::Impl
{
    explicit Impl(std::uint32_t workerCount)
        : m_queues(std::make_unique<TaskQueue[]>(workerCount + std::size_t{1}))
        , m_workerCount(workerCount)
    {
        m_threads.reserve(workerCount);
        try
        {
            for (std::uint32_t i = 0; i < workerCount; ++i)
            {
                m_threads.emplace_back([this, i] { RunWorker(i); });
            }
        }
        catch (...)
        {
            Join();
            throw;
        }
    }

    ~Impl() { Join(); }

    Impl(const Impl&) = delete;
    Impl& operator=(const Impl&) = delete;

    void Join() noexcept
    {
        m_signal.Stop();
        for (std::thread& thread : m_threads)
        {
            thread.join();
        }
        m_threads.clear();
    }

    // The last queue takes what threads outside the pool submit.
    TaskQueue& GetInjectionQueue() noexcept { return m_queues[m_workerCount]; }

    bool IsWorkerThread() const noexcept { return t_pool == this; }

    void Enqueue(TaskSlot& slot, bool isBehind = false) noexcept
    {
        const TaskPriority priority = slot.m_priority; // The slot may be gone once pushed.
        (IsWorkerThread() && !isBehind ? m_queues[t_workerIndex] : GetInjectionQueue()).Push(slot);
        m_signal.NotifyWork(priority);
    }

    // Any queued task at least as urgent as leastUrgent, the most urgent first.
    TaskSlot* TakeTask(TaskPriority leastUrgent) noexcept
    {
        const bool isWorker = IsWorkerThread();
        const std::uint32_t self = isWorker ? t_workerIndex : m_workerCount;
        for (std::size_t i = 0; i <= static_cast<std::size_t>(leastUrgent); ++i)
        {
            const auto priority = static_cast<TaskPriority>(i);
            if (isWorker)
            {
                if (TaskSlot* const slot = m_queues[self].PopNewest(priority))
                {
                    return slot;
                }
            }
            if (TaskSlot* const slot = GetInjectionQueue().PopOldest(priority))
            {
                return slot;
            }
            // Steal, starting after the own queue so that thieves spread out.
            for (std::uint32_t offset = 1; offset <= m_workerCount; ++offset)
            {
                const std::uint32_t victim = (self + offset) % (m_workerCount + 1);
                if (victim == m_workerCount)
                {
                    continue;
                }
                if (TaskSlot* const slot = m_queues[victim].PopOldest(priority))
                {
                    return slot;
                }
            }
        }
        return nullptr;
    }

    // A queued task that a thread waiting for the given one may run on top of its stack. Deep in the
    // stack, only one that the awaited task needs: those nest as deep as the program makes tasks wait
    // for each other, whatever the number of queued tasks.
    TaskSlot* TakeHelp(TaskHandle task, TaskPriority priority) noexcept
    {
        if (t_depth < kMaxHelpDepth)
        {
            return TakeTask(priority);
        }
        for (;;)
        {
            std::uint32_t generation = 0;
            TaskSlot* const slot = m_graph.FindQueuedRequirement(task, generation);
            if (slot == nullptr)
            {
                return nullptr;
            }
            // Fails if another thread has just taken it: search again.
            TaskQueue* const queue = slot->m_queue.load(std::memory_order_acquire);
            if (queue != nullptr && queue->Remove(*slot, generation))
            {
                return slot;
            }
        }
    }

    // noexcept: an exception escaping a task terminates the process.
    void Execute(TaskSlot& slot) noexcept
    {
        // Restored below: this may be running inside the Wait of another task.
        const TaskId outer =
            std::exchange(t_currentTask, TaskId{&slot, slot.m_generation.load(std::memory_order_relaxed)});
        ++t_depth;
        if (slot.m_function)
        {
            slot.m_function();
        }
        // The captures are destroyed before anyone can see the task as completed.
        slot.m_function = TaskFunction();
        t_currentTask = outer;
        --t_depth;

        TaskSlot* ready = m_graph.Complete(slot);
        while (ready != nullptr)
        {
            TaskSlot* const next = ready->m_next; // Enqueue overwrites the link.
            Enqueue(*ready);
            ready = next;
        }
        m_pendingTasks.fetch_sub(1);
        m_signal.NotifyCompletion(m_pendingTasks);
    }

    void RunWorker(std::uint32_t index) noexcept
    {
        t_pool = this;
        t_workerIndex = index;
        const bool isReserved = m_workerCount > 1 && index == 0;
        const TaskPriority leastUrgent = isReserved ? TaskPriority::Normal : TaskPriority::Background;
        for (;;)
        {
            const std::uint64_t epoch = m_signal.GetEpoch();
            if (TaskSlot* const slot = TakeTask(leastUrgent))
            {
                Execute(*slot);
            }
            else if (!m_signal.SleepWorker(epoch, isReserved, m_pendingTasks))
            {
                return;
            }
        }
    }

    void Wait(TaskHandle task, std::uint32_t generation) noexcept
    {
        bool isChecked = false;
        for (;;)
        {
            const std::uint64_t epoch = m_signal.GetEpoch();
            TaskPriority priority = TaskPriority::Normal;
            TaskId submitter;
            TaskSlot* const awaited = m_graph.FindPending(task, priority, submitter);
            if (awaited == nullptr)
            {
                return;
            }
            // Checked once: what matters is the call, not each turn of this loop.
            if (!isChecked)
            {
                REALITY_ASSERT_MSG(t_currentTask == TaskId{} || submitter == t_currentTask,
                                   "a task waits for a pending task that it did not submit");
                isChecked = true;
            }
            // The awaited task first: it keeps unrelated work off this stack.
            TaskQueue* const queue = awaited->m_queue.load(std::memory_order_acquire);
            if (queue != nullptr && queue->Remove(*awaited, generation))
            {
                Execute(*awaited);
            }
            else if (TaskSlot* const slot = TakeHelp(task, priority))
            {
                Execute(*slot);
            }
            else
            {
                m_signal.SleepWaiter(epoch);
            }
        }
    }

    TaskGraph m_graph;
    TaskSignal m_signal;
    std::unique_ptr<TaskQueue[]> m_queues;
    std::atomic<std::size_t> m_pendingTasks{0}; // Submitted and not completed.
    const std::uint32_t m_workerCount;
    std::vector<std::thread> m_threads;
};

ThreadPool::ThreadPool(std::uint32_t workerCount)
{
    REALITY_ASSERT_MSG(workerCount > 0, "a ThreadPool needs at least one worker");
    m_impl = std::make_unique<Impl>(std::max(workerCount, std::uint32_t{1}));
}

// Joined while m_impl is still set: draining tasks use the pool, and some standard libraries null
// a unique_ptr before destroying what it owns.
ThreadPool::~ThreadPool()
{
    m_impl->Join();
}

std::uint32_t ThreadPool::GetDefaultWorkerCount() noexcept
{
    const std::uint32_t hardware = std::thread::hardware_concurrency(); // Zero if unknown.
    return hardware > kEngineThreadCount ? hardware - kEngineThreadCount : 1;
}

std::uint32_t ThreadPool::GetWorkerCount() const noexcept
{
    return m_impl->m_workerCount;
}

TaskHandle ThreadPool::Submit(TaskFunction function, TaskPriority priority,
                              std::span<const TaskHandle> dependencies)
{
    REALITY_ASSERT_MSG(static_cast<bool>(function), "submitted an empty task");

    // Counted before it can run, so that the count never misses a task.
    m_impl->m_pendingTasks.fetch_add(1);
    TaskSubmission submission;
    try
    {
        submission = m_impl->m_graph.Add(std::move(function), priority, dependencies, t_currentTask);
    }
    catch (...)
    {
        m_impl->m_pendingTasks.fetch_sub(1);
        throw;
    }
    REALITY_ASSERT_MSG(!submission.m_hasLessUrgentDependency, "a task depends on a less urgent one");

    if (submission.m_ready != nullptr)
    {
        m_impl->Enqueue(*submission.m_ready);
    }
    return submission.m_handle;
}

TaskHandle ThreadPool::SubmitBehind(TaskFunction function, TaskPriority priority)
{
    REALITY_ASSERT_MSG(static_cast<bool>(function), "submitted an empty task");

    m_impl->m_pendingTasks.fetch_add(1);
    TaskSubmission submission;
    try
    {
        submission = m_impl->m_graph.Add(std::move(function), priority, {}, t_currentTask);
    }
    catch (...)
    {
        m_impl->m_pendingTasks.fetch_sub(1);
        throw;
    }
    m_impl->Enqueue(*submission.m_ready, true);
    return submission.m_handle;
}

bool ThreadPool::IsComplete(TaskHandle task) const noexcept
{
    return m_impl->m_graph.IsComplete(task);
}

void ThreadPool::Wait(TaskHandle task)
{
    m_impl->Wait(task, task.m_generation);
}

} // namespace reality::core
