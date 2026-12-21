#include <RealityCore/Threading/ThreadPool.h>

#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <atomic>
#include <cstdint>
#include <memory>
#include <thread>
#include <vector>

using namespace reality::core;

namespace
{

constexpr int kProducers = 4;
constexpr int kRootsPerProducer = 5000;
constexpr int kTasksPerRoot = 5;
constexpr int kTaskCount = kProducers * kRootsPerProducer * kTasksPerRoot; // 100,000.

struct Stress
{
    explicit Stress(std::uint32_t workers)
        : m_runs(std::make_unique<std::atomic<int>[]>(kTaskCount))
        , m_pool(workers)
    {
    }

    void Run(int id) { m_runs[id].fetch_add(1, std::memory_order_relaxed); }

    // A root with two children it waits for, and two tasks that depend on the root and on the
    // previous root of the same producer.
    void Produce(int producer)
    {
        TaskHandle previous;
        for (int i = 0; i < kRootsPerProducer; ++i)
        {
            const int id = (producer * kRootsPerProducer + i) * kTasksPerRoot;
            // Every third group is Background, so that both priorities compete.
            const auto priority = i % 3 == 0 ? TaskPriority::Background : TaskPriority::Normal;
            const TaskHandle root = m_pool.Submit(
                [this, id, priority] {
                    const TaskHandle first = m_pool.Submit([this, id] { Run(id + 1); }, priority);
                    const TaskHandle second = m_pool.Submit([this, id] { Run(id + 2); }, priority,
                                                            std::span<const TaskHandle>(&first, 1));
                    m_pool.Wait(second);
                    Run(id);
                },
                priority);
            const std::array dependencies{root, previous};
            const auto check = [this, id](int offset) {
                if (m_runs[id].load() != 1 || m_runs[id + 2].load() != 1)
                {
                    m_areOrdered = false;
                }
                Run(id + offset);
            };
            // Background dependents may follow either priority; Normal ones may not.
            const TaskHandle after =
                m_pool.Submit([check] { check(3); }, TaskPriority::Background, dependencies);
            previous = m_pool.Submit([check] { check(4); }, TaskPriority::Background,
                                     std::span<const TaskHandle>(&after, 1));
            if (i % 500 == 499)
            {
                m_pool.Wait(previous);
            }
        }
        m_pool.Wait(previous);
    }

    int CountWrong() const
    {
        int wrong = 0;
        for (int i = 0; i < kTaskCount; ++i)
        {
            wrong += m_runs[i].load() != 1 ? 1 : 0;
        }
        return wrong;
    }

    std::unique_ptr<std::atomic<int>[]> m_runs;
    std::atomic<bool> m_areOrdered{true};
    ThreadPool m_pool; // Last, so that it is destroyed first.
};

} // namespace

TEST_CASE("ThreadPool stress: 100k tasks from several threads, none lost or repeated")
{
    for (const std::uint32_t workers : {1u, std::max(2u, ThreadPool::GetDefaultWorkerCount())})
    {
        Stress stress(workers);
        std::vector<std::thread> producers;
        for (int producer = 0; producer < kProducers; ++producer)
        {
            producers.emplace_back([&stress, producer] { stress.Produce(producer); });
        }
        for (std::thread& producer : producers)
        {
            producer.join();
        }
        // Each producer's chain of dependents ends in the task it waited for, so all have run.
        CHECK(stress.CountWrong() == 0);
        CHECK(stress.m_areOrdered.load());
    }
}

TEST_CASE("ThreadPool stress: the destructor drains 100k independent tasks")
{
    std::atomic<int> count{0};
    {
        ThreadPool pool(ThreadPool::GetDefaultWorkerCount());
        for (int i = 0; i < 100000; ++i)
        {
            pool.Submit([&count] { count.fetch_add(1, std::memory_order_relaxed); });
        }
    }
    CHECK(count == 100000);
}
