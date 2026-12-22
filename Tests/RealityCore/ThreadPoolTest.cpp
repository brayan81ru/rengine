#include <RealityCore/Threading/ThreadPool.h>

#include "AllocationCounter.h"
#include "ScopedAssertRecorder.h"

#include <doctest/doctest.h>

#include <array>
#include <atomic>
#include <cstdint>
#include <memory>
#include <thread>
#include <vector>

using namespace reality::core;

namespace
{

void SpinUntil(const std::atomic<bool>& flag)
{
    while (!flag.load())
    {
        std::this_thread::yield();
    }
}

// Waits without helping, so that only the workers run tasks.
void PollUntilComplete(const ThreadPool& pool, TaskHandle task)
{
    while (!pool.IsComplete(task))
    {
        std::this_thread::yield();
    }
}

} // namespace

TEST_CASE("ThreadPool: worker count")
{
    ThreadPool pool(3);
    CHECK(pool.GetWorkerCount() == 3);
    CHECK(ThreadPool::GetDefaultWorkerCount() >= 1);
}

TEST_CASE("ThreadPool: a null handle counts as completed")
{
    ThreadPool pool(1);
    const TaskHandle null;
    CHECK(null.IsNull());
    CHECK(pool.IsComplete(null));
    pool.Wait(null);
}

TEST_CASE("ThreadPool: what a task writes is visible after waiting")
{
    ThreadPool pool(2);
    int value = 0;
    const TaskHandle task = pool.Submit([&value] { value = 42; });
    CHECK_FALSE(task.IsNull());
    pool.Wait(task);
    CHECK(pool.IsComplete(task));
    CHECK(value == 42);
}

TEST_CASE("ThreadPool: an old handle stays completed when its slot is reused")
{
    ThreadPool pool(1);
    const TaskHandle old = pool.Submit([] {});
    pool.Wait(old);
    std::atomic<bool> release{false};
    const TaskHandle current = pool.Submit([&release] { SpinUntil(release); });
    CHECK_FALSE(old == current);
    CHECK(pool.IsComplete(old));
    CHECK_FALSE(pool.IsComplete(current));
    release = true;
    pool.Wait(current);
}

TEST_CASE("ThreadPool: dependencies order a diamond, completed and null ones are ignored")
{
    for (const std::uint32_t workers : {1u, 4u})
    {
        ThreadPool pool(workers);
        const TaskHandle done = pool.Submit([] {});
        pool.Wait(done);

        std::atomic<bool> release{false};
        int a = 0;
        int b = 0;
        int c = 0;
        int d = 0;
        const TaskHandle top = pool.Submit([&] {
            SpinUntil(release);
            a = 1;
        });
        const std::array fromTop{top, done, TaskHandle(), top}; // Twice on purpose.
        const TaskHandle left = pool.Submit([&] { b = a + 1; }, TaskPriority::Normal, fromTop);
        const TaskHandle right = pool.Submit([&] { c = a + 2; }, TaskPriority::Normal, fromTop);
        const std::array sides{left, right};
        const TaskHandle bottom = pool.Submit([&] { d = b + c; }, TaskPriority::Normal, sides);
        CHECK_FALSE(pool.IsComplete(bottom));
        release = true;
        pool.Wait(bottom);
        CHECK(d == 5);
    }
}

TEST_CASE("ThreadPool: a long dependency chain runs in order")
{
    ThreadPool pool(4);
    int next = 0;
    bool isOrdered = true;
    TaskHandle previous;
    for (int i = 0; i < 2000; ++i)
    {
        previous = pool.Submit([&, i] { isOrdered = isOrdered && next++ == i; }, TaskPriority::Normal,
                               std::span<const TaskHandle>(&previous, 1));
    }
    pool.Wait(previous);
    CHECK(next == 2000);
    CHECK(isOrdered);
}

namespace
{

// Fork-join that waits inside tasks.
std::uint64_t Fibonacci(ThreadPool& pool, std::uint32_t n)
{
    if (n < 2)
    {
        return n;
    }
    std::uint64_t left = 0;
    const TaskHandle child = pool.Submit([&pool, &left, n] { left = Fibonacci(pool, n - 1); });
    const std::uint64_t right = Fibonacci(pool, n - 2);
    pool.Wait(child);
    return left + right;
}

} // namespace

TEST_CASE("ThreadPool: nested waits do not deadlock")
{
    for (const std::uint32_t workers : {1u, 2u, 8u})
    {
        ThreadPool pool(workers);
        std::uint64_t result = 0;
        const TaskHandle root = pool.Submit([&] { result = Fibonacci(pool, 16); });
        pool.Wait(root);
        CHECK(result == 987);
    }
}

TEST_CASE("ThreadPool: waiting for a Normal task never runs Background ones")
{
    ThreadPool pool(1);
    std::atomic<bool> started{false};
    std::atomic<bool> release{false};
    const TaskHandle blocker = pool.Submit([&] {
        started = true;
        SpinUntil(release);
    });
    SpinUntil(started);

    std::atomic<bool> ranBackground{false};
    const TaskHandle background = pool.Submit([&] { ranBackground = true; }, TaskPriority::Background);
    std::thread::id runner;
    const TaskHandle normal = pool.Submit([&] { runner = std::this_thread::get_id(); });
    pool.Wait(normal);
    CHECK(runner == std::this_thread::get_id());
    CHECK_FALSE(ranBackground.load());
    release = true;
    pool.Wait(blocker);
    pool.Wait(background);
    CHECK(ranBackground.load());
}

TEST_CASE("ThreadPool: Background tasks leave one worker for Normal ones")
{
    ThreadPool pool(2);
    std::atomic<bool> release{false};
    std::vector<TaskHandle> blockers;
    for (int i = 0; i < 16; ++i)
    {
        blockers.push_back(pool.Submit([&release] { SpinUntil(release); }, TaskPriority::Background));
    }
    for (int i = 0; i < 100; ++i)
    {
        PollUntilComplete(pool, pool.Submit([] {}));
    }
    release = true;
    for (const TaskHandle blocker : blockers)
    {
        pool.Wait(blocker);
    }
}

TEST_CASE("ThreadPool: a task waits for its Background child on every worker")
{
    for (const std::uint32_t workers : {1u, 2u, 4u})
    {
        ThreadPool pool(workers);
        std::atomic<int> children{0};
        std::vector<TaskHandle> parents;
        for (int i = 0; i < 64; ++i)
        {
            parents.push_back(pool.Submit([&] {
                const TaskHandle first = pool.Submit([] {}, TaskPriority::Background);
                const TaskHandle child =
                    pool.Submit([&] { ++children; }, TaskPriority::Background,
                                std::span<const TaskHandle>(&first, 1));
                pool.Wait(child);
            }));
        }
        for (const TaskHandle parent : parents)
        {
            PollUntilComplete(pool, parent);
        }
        CHECK(children == 64);
    }
}

TEST_CASE("ThreadPool: sleeping workers are woken by every submission")
{
    ThreadPool pool(4);
    std::atomic<int> count{0};
    for (int i = 0; i < 5000; ++i)
    {
        const auto priority = i % 2 == 0 ? TaskPriority::Normal : TaskPriority::Background;
        PollUntilComplete(pool, pool.Submit([&count] { ++count; }, priority));
    }
    CHECK(count == 5000);
}

TEST_CASE("ThreadPool: depending on a pending less urgent task asserts")
{
    const ScopedAssertRecorder asserts;
    ThreadPool pool(2);
    std::atomic<bool> release{false};
    const TaskHandle background = pool.Submit([&release] { SpinUntil(release); }, TaskPriority::Background);
    const TaskHandle normal =
        pool.Submit([] {}, TaskPriority::Normal, std::span<const TaskHandle>(&background, 1));
    CHECK(asserts.GetCount() == 1);
    release = true;
    pool.Wait(normal);
    // Completed by now: no longer an inversion.
    pool.Wait(pool.Submit([] {}, TaskPriority::Normal, std::span<const TaskHandle>(&background, 1)));
    CHECK(asserts.GetCount() == 1);
}

TEST_CASE("ThreadPool: no allocations once warmed up")
{
    ThreadPool pool(1);
    std::size_t workerBefore = 0;
    std::size_t workerAfter = 0;
    const auto frame = [&pool] {
        TaskHandle previous;
        for (int i = 0; i < 100; ++i)
        {
            previous = pool.Submit([] {}, TaskPriority::Normal, std::span<const TaskHandle>(&previous, 1));
        }
        pool.Wait(previous);
    };
    frame();
    PollUntilComplete(pool, pool.Submit([&] { workerBefore = AllocationCounter::GetCount(); }));
    const std::size_t before = AllocationCounter::GetCount();
    for (int i = 0; i < 10; ++i)
    {
        frame();
    }
    CHECK(AllocationCounter::GetCount() == before);
    PollUntilComplete(pool, pool.Submit([&] { workerAfter = AllocationCounter::GetCount(); }));
    CHECK(workerAfter == workerBefore);
}

TEST_CASE("ThreadPool: the destructor completes everything, including what tasks submit")
{
    for (const std::uint32_t workers : {1u, 4u})
    {
        std::atomic<int> count{0};
        const auto token = std::make_shared<int>(0);
        {
            ThreadPool pool(workers);
            for (int i = 0; i < 500; ++i)
            {
                const TaskHandle parent = pool.Submit([&pool, &count, token] {
                    ++count;
                    pool.Submit(
                        [&pool, &count, token] {
                            ++count;
                            pool.Submit([&count, token] { ++count; }, TaskPriority::Background);
                        },
                        TaskPriority::Background);
                });
                pool.Submit([&count, token] { ++count; }, TaskPriority::Background,
                            std::span<const TaskHandle>(&parent, 1));
            }
        }
        CHECK(count == 2000);
        CHECK(token.use_count() == 1);
    }
}

TEST_CASE("ThreadPool: repeated construction and destruction")
{
    std::atomic<int> count{0};
    for (int i = 0; i < 200; ++i)
    {
        ThreadPool pool(1 + static_cast<std::uint32_t>(i % 4));
        if (i % 2 == 0)
        {
            pool.Submit([&count] { ++count; });
        }
    }
    CHECK(count == 100);
}

namespace
{

// Submits root and lets the only worker run it and everything it submits.
template <typename Function>
void RunAsTask(ThreadPool& pool, Function root)
{
    PollUntilComplete(pool, pool.Submit(root));
}

} // namespace

TEST_CASE("ThreadPool: a task waiting for a pending task it did not submit asserts")
{
    const ScopedAssertRecorder asserts;
    ThreadPool pool(1);
    std::atomic<bool> go{false};
    TaskHandle foreign;
    const TaskHandle waiter = pool.Submit([&] {
        SpinUntil(go);
        pool.Wait(foreign);
    });
    foreign = pool.Submit([] {}); // Stays queued: the only worker is busy with the waiter.
    go = true;
    PollUntilComplete(pool, waiter);
    CHECK(asserts.GetCount() == 1);
}

TEST_CASE("ThreadPool: waiting for a sibling or a grandchild asserts")
{
    const ScopedAssertRecorder asserts;
    ThreadPool pool(1);
    RunAsTask(pool, [&pool] {
        const TaskHandle sibling = pool.Submit([] {});
        pool.Wait(pool.Submit([&pool, sibling] { pool.Wait(sibling); }));
    });
    CHECK(asserts.GetCount() == 1);

    RunAsTask(pool, [&pool] {
        TaskHandle grandchild;
        pool.Wait(pool.Submit([&] { grandchild = pool.Submit([] {}); }));
        pool.Wait(grandchild);
    });
    CHECK(asserts.GetCount() == 2);
}

TEST_CASE("ThreadPool: the current task is restored after running others inside Wait")
{
    const ScopedAssertRecorder asserts;
    ThreadPool pool(1);
    std::atomic<bool> go{false};
    TaskHandle foreign;
    const TaskHandle root = pool.Submit([&] {
        SpinUntil(go);
        const TaskHandle first = pool.Submit([] {});
        // Runs inside this Wait, and runs its own child inside another one.
        pool.Wait(pool.Submit([&pool] { pool.Wait(pool.Submit([] {})); }));
        pool.Wait(first);
        CHECK(asserts.GetCount() == 0);
        pool.Wait(foreign);
    });
    foreign = pool.Submit([] {}, TaskPriority::Normal);
    go = true;
    PollUntilComplete(pool, root);
    CHECK(asserts.GetCount() == 1);
}

TEST_CASE("ThreadPool: waiting for a child or a completed task does not assert")
{
    const ScopedAssertRecorder asserts;
    ThreadPool pool(1);
    const TaskHandle done = pool.Submit([] {});
    pool.Wait(done);
    RunAsTask(pool, [&pool, done] {
        pool.Wait(done);
        pool.Wait(TaskHandle());
        // A child that is queued later, by whoever completes its dependency.
        const TaskHandle first = pool.Submit([] {});
        pool.Wait(pool.Submit([] {}, TaskPriority::Normal, std::span<const TaskHandle>(&first, 1)));
    });
    CHECK(asserts.GetCount() == 0);
}

TEST_CASE("ThreadPool: waiting from a thread outside the pool does not assert")
{
    const ScopedAssertRecorder asserts;
    ThreadPool pool(1);
    std::atomic<bool> started{false};
    std::atomic<bool> release{false};
    const TaskHandle blocker = pool.Submit([&] {
        started = true;
        SpinUntil(release);
    });
    SpinUntil(started);
    // Both run on this thread, which belongs to no task again after the first one.
    const TaskHandle first = pool.Submit([] {});
    const TaskHandle second = pool.Submit([] {});
    pool.Wait(first);
    pool.Wait(second);
    release = true;
    pool.Wait(blocker);
    CHECK(asserts.GetCount() == 0);
}

TEST_CASE("ThreadPool: a child submitted to another pool can be waited for")
{
    const ScopedAssertRecorder asserts;
    ThreadPool other(1);
    ThreadPool pool(1);
    RunAsTask(pool, [&other] { other.Wait(other.Submit([] {})); });
    CHECK(asserts.GetCount() == 0);
}

namespace
{

// Tasks of the test below that are on the stack of the current thread, and the most there have been.
thread_local int t_nestedRoots = 0;
std::atomic<int> g_maxNestedRoots{0};

} // namespace

// Threads other than the engine's may have small stacks, 512 KB on macOS, so that how much a Wait
// piles up must not depend on how many tasks are queued.
TEST_CASE("ThreadPool: waits do not nest without bound, and still run every dependency they need")
{
    constexpr int kRoots = 500;
    // Only a waiting thread can run anything while the only worker is blocked.
    ThreadPool pool(1);
    std::atomic<bool> started{false};
    std::atomic<bool> release{false};
    const TaskHandle blocker = pool.Submit([&] {
        started = true;
        SpinUntil(release);
    });
    SpinUntil(started);

    g_maxNestedRoots = 0;
    std::atomic<int> count{0};
    std::vector<TaskHandle> roots;
    for (int i = 0; i < kRoots; ++i)
    {
        roots.push_back(pool.Submit([&pool, &count] {
            const int depth = ++t_nestedRoots;
            if (depth > g_maxNestedRoots.load())
            {
                g_maxNestedRoots = depth;
            }
            // The awaited task is not queued until two levels of dependencies have run.
            const TaskHandle first = pool.Submit([&count] { ++count; });
            const std::array fromFirst{first};
            const std::array sides{
                pool.Submit([&count] { ++count; }, TaskPriority::Normal, fromFirst),
                pool.Submit([&count] { ++count; }, TaskPriority::Normal, fromFirst)};
            pool.Wait(pool.Submit([&count] { ++count; }, TaskPriority::Normal, sides));
            --t_nestedRoots;
        }));
    }
    for (const TaskHandle root : roots)
    {
        pool.Wait(root);
    }
    CHECK(count == 4 * kRoots);
    CHECK(g_maxNestedRoots.load() <= 16);
    release = true;
    pool.Wait(blocker);
}
