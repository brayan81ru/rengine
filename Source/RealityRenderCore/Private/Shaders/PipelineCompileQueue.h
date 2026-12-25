#pragma once

#include <RealityCore/Threading/TaskFunction.h>
#include <RealityRenderCore/Shaders/PipelineUrgency.h>

#include <cstdint>
#include <memory>

namespace reality::core
{
class ThreadPool;
}

namespace reality::rendercore
{

// The creations that wait for a worker, the most urgent first and, among equals, in order of arrival.
//
// ThreadPool only has two priorities, and a queue of its own for each worker: a pipeline that the scene needs now would wait
// behind the hundreds that are only predicted. Here the order is decided when a worker becomes free, and only a limited
// number of workers is busy at once, because creating a pipeline takes from milliseconds to seconds and cannot be
// interrupted.
//
// Each task of the pool, of TaskPriority::Background, runs one creation and submits the next task: the loads of assets take
// turns with them.
//
// Ownership: PipelineLibrary. The pool must outlive it.
// Threads: safe from any thread.
class PipelineCompileQueue
{
public:
    using JobId = std::uint64_t; // Never 0, and never repeated.

    explicit PipelineCompileQueue(core::ThreadPool& workers);

    // Drops what has not started, and waits for the rest.
    ~PipelineCompileQueue();

    PipelineCompileQueue(const PipelineCompileQueue&) = delete;
    PipelineCompileQueue& operator=(const PipelineCompileQueue&) = delete;

    JobId Submit(core::TaskFunction job, PipelineUrgency urgency);

    // Moves a job that has not started forward. Nothing to do if it has, or if it is that urgent already.
    void Raise(JobId job, PipelineUrgency urgency);

    // How many jobs may run at once: at least 1 (asserted). Lowering it does not stop the ones that are running.
    void SetWorkerLimit(std::uint32_t limit);

    // Everything that the job wrote is visible to whoever sees true.
    bool IsComplete(JobId job) const;

    // Returns once the job has completed. If it had not started, the calling thread runs it, over the limit; it never runs
    // another one. Not from a job.
    void Wait(JobId job);

private:
    struct Impl;
    std::unique_ptr<Impl> m_impl;
};

} // namespace reality::rendercore
