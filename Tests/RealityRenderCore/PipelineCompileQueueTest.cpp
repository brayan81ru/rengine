// The order, the limit of workers and the destruction of the queue that creates pipelines.
#include "Shaders/PipelineCompileQueue.h"

#include <RealityCore/Threading/ThreadPool.h>

#include <doctest/doctest.h>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <mutex>
#include <thread>
#include <vector>

using namespace reality;
using namespace reality::rendercore;

namespace
{

// Appends to a list from any thread.
struct Order
{
    void Add(int value)
    {
        const std::scoped_lock lock(mutex);
        values.push_back(value);
    }

    std::mutex mutex{};
    std::vector<int> values{};
};

void SleepUntil(const std::atomic<bool>& flag)
{
    while (!flag)
    {
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
}

} // namespace

TEST_CASE("The queue runs the most urgent first, and a task of others goes between its jobs")
{
    Order order;
    std::atomic<bool> hasStarted{false};
    std::atomic<bool> isReleased{false};
    core::ThreadPool workers(1);
    PipelineCompileQueue queue(workers);

    static_cast<void>(queue.Submit(
        [&]
        {
            hasStarted = true;
            SleepUntil(isReleased);
            order.Add(0);
        },
        PipelineUrgency::Required));
    SleepUntil(hasStarted);
    static_cast<void>(queue.Submit([&] { order.Add(3); }, PipelineUrgency::Predicted));
    const auto raised = queue.Submit([&] { order.Add(2); }, PipelineUrgency::Predicted);
    const auto last = queue.Submit([&] { order.Add(4); }, PipelineUrgency::Predicted);
    static_cast<void>(queue.Submit([&] { order.Add(1); }, PipelineUrgency::InUse));
    queue.Raise(raised, PipelineUrgency::InUse); // Older than 1, so it goes before.
    const core::TaskHandle other =
        workers.Submit([&] { order.Add(100); }, core::TaskPriority::Background);
    CHECK_FALSE(queue.IsComplete(last));
    isReleased = true;
    // Without ThreadPool::Wait, which would run the task in this thread.
    while (!queue.IsComplete(last) || !workers.IsComplete(other))
    {
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    CHECK(order.values == std::vector<int>{0, 100, 2, 1, 3, 4});
}

TEST_CASE("The queue keeps to its limit of workers, Wait runs a job that has not started, and destroying drops the rest")
{
    std::atomic<int> running{0};
    std::atomic<int> most{0};
    std::atomic<int> done{0};
    core::ThreadPool workers(4);
    {
        PipelineCompileQueue queue(workers);
        queue.SetWorkerLimit(2);
        std::vector<PipelineCompileQueue::JobId> jobs;
        for (int i = 0; i < 16; ++i)
        {
            jobs.push_back(queue.Submit(
                [&]
                {
                    const int now = ++running;
                    int seen = most.load();
                    while (now > seen && !most.compare_exchange_weak(seen, now))
                    {
                    }
                    std::this_thread::sleep_for(std::chrono::milliseconds(2));
                    --running;
                    ++done;
                },
                PipelineUrgency::InUse));
        }
        for (const PipelineCompileQueue::JobId job : jobs)
        {
            while (!queue.IsComplete(job))
            {
                std::this_thread::sleep_for(std::chrono::milliseconds(1));
            }
        }
        CHECK(most.load() <= 2);
        CHECK(done.load() == 16);
    }

    std::atomic<bool> isReleased{false};
    std::atomic<bool> hasStarted{false};
    bool ranHere = false;
    bool ranDropped = false;
    std::thread releaser;
    {
        PipelineCompileQueue queue(workers);
        static_cast<void>(queue.Submit(
            [&]
            {
                hasStarted = true;
                SleepUntil(isReleased);
            },
            PipelineUrgency::Required));
        SleepUntil(hasStarted);
        const auto here = std::this_thread::get_id();
        const auto waited =
            queue.Submit([&] { ranHere = std::this_thread::get_id() == here; }, PipelineUrgency::Predicted);
        static_cast<void>(queue.Submit([&] { ranDropped = true; }, PipelineUrgency::Predicted));
        queue.Wait(waited);
        CHECK(ranHere);
        releaser = std::thread(
            [&]
            {
                std::this_thread::sleep_for(std::chrono::milliseconds(20));
                isReleased = true;
            });
        // Waits for the job that runs, and drops the other.
    }
    CHECK(isReleased.load());
    CHECK_FALSE(ranDropped);
    releaser.join();
}
