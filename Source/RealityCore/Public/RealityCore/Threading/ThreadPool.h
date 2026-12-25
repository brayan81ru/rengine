#pragma once

#include <RealityCore/Threading/TaskFunction.h>
#include <RealityCore/Threading/TaskHandle.h>
#include <RealityCore/Threading/TaskPriority.h>

#include <cstdint>
#include <memory>
#include <span>

namespace reality::core
{

// Worker threads with one queue each and work stealing.
//
// Ownership: owns the threads and the submitted tasks. The application owns the pool and passes it
// by reference; there is no global instance.
// Lifetime: must outlive every object whose tasks it runs. The destructor completes all submitted
// tasks, including those they submit, and joins. No other thread may use the pool meanwhile.
// Threads: Submit, IsComplete and Wait are safe from any thread, tasks included.
//
// Everything written before Submit is visible to the task, and everything a task wrote is visible
// to its dependents and to whoever observes its completion.
//
// Submitting and completing a task take locks shared by the whole pool: group small items into one
// task instead of submitting one per item.
//
// Tasks must not throw: an escaping exception terminates the process.
class ThreadPool
{
public:
    // workerCount must be greater than zero. Throws std::system_error if a thread cannot start.
    explicit ThreadPool(std::uint32_t workerCount);
    ~ThreadPool();

    ThreadPool(const ThreadPool&) = delete;
    ThreadPool& operator=(const ThreadPool&) = delete;

    // Hardware threads minus the Game, Render and Physics threads, and at least one.
    static std::uint32_t GetDefaultWorkerCount() noexcept;

    std::uint32_t GetWorkerCount() const noexcept;

    // Queues a task that starts once every dependency has completed. The span is only read during
    // the call. Never blocks waiting for room: storage grows and throws std::bad_alloc.
    //
    // A task must not depend on a less urgent one, which would delay it unboundedly (asserted for
    // dependencies that are still pending).
    //
    // At least one worker is always left for Normal tasks if there are two or more, however many
    // Background tasks are queued. The exception is that worker waiting for a Background task.
    TaskHandle Submit(TaskFunction function, TaskPriority priority = TaskPriority::Normal,
                      std::span<const TaskHandle> dependencies = {});

    // The same without dependencies, but it goes behind the tasks already queued also when a task calls it. Submit puts
    // what a worker submits in front of its own queue, so a task that submits its own continuation would otherwise run it
    // before what others queued.
    TaskHandle SubmitBehind(TaskFunction function, TaskPriority priority);

    bool IsComplete(TaskHandle task) const noexcept;

    // Returns once the task has completed. Meanwhile, the calling thread runs other queued tasks at
    // least as urgent as the awaited one, and sleeps if there are none. Deep in nested waits it only
    // runs the awaited task and its dependencies, so that the number of queued tasks never decides
    // how much stack is used. Therefore:
    // - Never call it holding a lock, nor from a thread with a deadline, such as the audio thread.
    // - Inside a task, wait only for tasks submitted by that same task; otherwise the awaited task
    //   may be suspended below on this very stack, which deadlocks. Use dependencies instead.
    //   Asserted if the awaited task is still pending, so a violation that happens to find it
    //   completed goes unnoticed.
    // - For the same reason, what a task waits for must not depend on a task that may wait for it,
    //   directly or through its own children. This indirect deadlock is NOT detected: a child that
    //   depends on an unrelated task passes the check even if that task ends up waiting for it.
    void Wait(TaskHandle task);

private:
    struct Impl;
    std::unique_ptr<Impl> m_impl;
};

} // namespace reality::core
