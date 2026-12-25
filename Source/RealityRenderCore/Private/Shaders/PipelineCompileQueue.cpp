#include "Shaders/PipelineCompileQueue.h"

#include <RealityCore/Assert/Assert.h>
#include <RealityCore/Threading/ThreadPool.h>

#include <algorithm>
#include <condition_variable>
#include <map>
#include <mutex>
#include <unordered_map>
#include <unordered_set>
#include <utility>

namespace reality::rendercore
{

struct PipelineCompileQueue::Impl
{
    // Shared with the tasks of the pool, which may start after the queue is gone.
    struct State
    {
        using Order = std::pair<PipelineUrgency, JobId>; // The first is the next one.

        explicit State(core::ThreadPool& pool)
            : workers(pool)
        {
        }

        // Submits the tasks that there is room and work for. With mutex locked.
        static void Pump(const std::shared_ptr<State>& state)
        {
            while (!state->isStopping && state->active + state->queued < state->limit &&
                   state->queued < state->pending.size())
            {
                ++state->queued;
                state->workers.SubmitBehind([state] { Run(state); }, core::TaskPriority::Background);
            }
        }

        // One task of the pool.
        static void Run(const std::shared_ptr<State>& state)
        {
            std::unique_lock lock(state->mutex);
            --state->queued;
            if (state->isStopping || state->pending.empty() || state->active >= state->limit)
            {
                return;
            }
            const auto next = state->pending.begin();
            const JobId id = next->first.second;
            core::TaskFunction job = std::move(next->second);
            state->pending.erase(next);
            state->waiting.erase(id);
            ++state->active;
            Execute(*state, id, job, lock);
            --state->active;
            Pump(state);
        }

        // Runs a job that has been taken out of pending. lock is released meanwhile.
        static void Execute(State& state, JobId id, core::TaskFunction& job, std::unique_lock<std::mutex>& lock)
        {
            state.running.insert(id);
            lock.unlock();
            job();
            job = core::TaskFunction();
            lock.lock();
            state.running.erase(id);
            state.completed.notify_all();
        }

        core::ThreadPool& workers; // Only used while the queue is alive.
        std::mutex mutex{};
        std::condition_variable completed{};
        std::map<Order, core::TaskFunction> pending{};
        std::unordered_map<JobId, PipelineUrgency> waiting{}; // The urgency of each pending job.
        std::unordered_set<JobId> running{};
        std::uint32_t limit = 1;
        std::uint32_t queued = 0; // Tasks of the pool that have not started.
        std::uint32_t active = 0; // Tasks of the pool that run a job.
        JobId nextId = 1;
        bool isStopping = false;
    };

    std::shared_ptr<State> state{};
};

PipelineCompileQueue::PipelineCompileQueue(core::ThreadPool& workers)
    : m_impl(std::make_unique<Impl>())
{
    m_impl->state = std::make_shared<Impl::State>(workers);
}

PipelineCompileQueue::~PipelineCompileQueue()
{
    Impl::State& state = *m_impl->state;
    std::unique_lock lock(state.mutex);
    state.isStopping = true;
    state.pending.clear();
    state.waiting.clear();
    state.completed.wait(lock, [&] { return state.running.empty(); });
}

PipelineCompileQueue::JobId PipelineCompileQueue::Submit(core::TaskFunction job, PipelineUrgency urgency)
{
    Impl::State& state = *m_impl->state;
    const std::scoped_lock lock(state.mutex);
    const JobId id = state.nextId++;
    state.pending.emplace(Impl::State::Order{urgency, id}, std::move(job));
    state.waiting.emplace(id, urgency);
    Impl::State::Pump(m_impl->state);
    return id;
}

void PipelineCompileQueue::Raise(JobId job, PipelineUrgency urgency)
{
    Impl::State& state = *m_impl->state;
    const std::scoped_lock lock(state.mutex);
    const auto found = state.waiting.find(job);
    if (found == state.waiting.end() || urgency >= found->second)
    {
        return;
    }
    auto node = state.pending.extract(Impl::State::Order{found->second, job});
    node.key().first = urgency;
    state.pending.insert(std::move(node));
    found->second = urgency;
}

void PipelineCompileQueue::SetWorkerLimit(std::uint32_t limit)
{
    REALITY_ASSERT(limit >= 1);
    const std::scoped_lock lock(m_impl->state->mutex);
    m_impl->state->limit = std::max(limit, std::uint32_t{1});
    Impl::State::Pump(m_impl->state);
}

bool PipelineCompileQueue::IsComplete(JobId job) const
{
    const Impl::State& state = *m_impl->state;
    const std::scoped_lock lock(m_impl->state->mutex);
    return !state.waiting.contains(job) && !state.running.contains(job);
}

void PipelineCompileQueue::Wait(JobId job)
{
    Impl::State& state = *m_impl->state;
    std::unique_lock lock(state.mutex);
    if (const auto found = state.waiting.find(job); found != state.waiting.end())
    {
        const auto node = state.pending.find(Impl::State::Order{found->second, job});
        core::TaskFunction function = std::move(node->second);
        state.pending.erase(node);
        state.waiting.erase(found);
        Impl::State::Execute(state, job, function, lock);
        return;
    }
    state.completed.wait(lock, [&] { return !state.running.contains(job); });
}

} // namespace reality::rendercore
