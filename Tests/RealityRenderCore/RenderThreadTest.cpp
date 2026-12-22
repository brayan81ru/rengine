#include <RealityRenderCore/RenderThread/ProxyBuffer.h>
#include <RealityRenderCore/RenderThread/RenderThread.h>

#include "../RealityCore/ScopedAssertRecorder.h"

#include <RealityCore/CVar/CVarRegistry.h>

#include <doctest/doctest.h>

#include <array>
#include <atomic>
#include <chrono>
#include <cstdint>
#include <latch>
#include <memory>
#include <thread>
#include <utility>
#include <vector>

using namespace reality::core;
using namespace reality::rendercore;

namespace
{

constexpr const char* kBufferCount = "r.RenderThread.BufferCount";

// Sets the CVar while alive.
class ScopedBufferCount
{
public:
    explicit ScopedBufferCount(std::int32_t count) { Set(count); }
    ~ScopedBufferCount() { CVarRegistry::Get().Clear(kBufferCount, CVarLayer::Runtime); }

    ScopedBufferCount(const ScopedBufferCount&) = delete;
    ScopedBufferCount& operator=(const ScopedBufferCount&) = delete;

    static void Set(std::int32_t count)
    {
        CVarRegistry::Get().Set(kBufferCount, CVarValue{count}, CVarLayer::Runtime);
    }
};

// Keeps a command of the Render Thread waiting until Open.
struct Gate
{
    std::latch latch{1};

    void Wait() { latch.wait(); }
    void Open() { latch.count_down(); }
};

// Opens the gate from another thread once the test is about to block. The pause only gives a BeginFrame that
// wrongly returns early the chance to be caught; a correct one passes however long anything takes.
std::thread OpenWhenBlocked(Gate& gate, std::atomic<bool>& isOpen)
{
    return std::thread([&gate, &isOpen] {
        std::this_thread::sleep_for(std::chrono::milliseconds(20));
        isOpen = true;
        gate.Open();
    });
}

} // namespace

TEST_CASE("RenderThread runs frames and commands in the order they were queued")
{
    std::vector<int> order; // Render Thread only, until the Flush.
    RenderThread renderThread;
    CHECK_FALSE(renderThread.IsCurrent());

    renderThread.Enqueue([&] { order.push_back(1); });
    renderThread.BeginFrame();
    renderThread.Enqueue([&] { order.push_back(2); });
    renderThread.EndFrame([&] {
        order.push_back(renderThread.IsCurrent() ? 3 : -1);
        // Runs after what is already queued.
        renderThread.Enqueue([&] { order.push_back(5); });
    });
    renderThread.Enqueue([&] { order.push_back(4); });
    renderThread.Flush();
    renderThread.Flush(); // For what the frame queued, if it had not run yet.

    // The command of the frame may be queued before or after the one of this thread.
    REQUIRE(order.size() == 5);
    CHECK(order[0] == 1);
    CHECK(order[1] == 2);
    CHECK(order[2] == 3);
    CHECK(order[3] + order[4] == 9);
    CHECK(renderThread.GetStats().submittedFrames == 1);
    CHECK(renderThread.GetStats().completedFrames == 1);
}

TEST_CASE("RenderThread keeps the order of each thread that queues commands")
{
    constexpr std::uint32_t kThreads = 4;
    constexpr std::uint32_t kCommands = 2000;
    std::array<std::uint32_t, kThreads> next{}; // Render Thread only, until the Flush.
    std::uint32_t outOfOrder = 0;
    RenderThread renderThread;

    std::vector<std::thread> threads;
    for (std::uint32_t thread = 0; thread < kThreads; ++thread)
    {
        threads.emplace_back([&, thread] {
            for (std::uint32_t i = 0; i < kCommands; ++i)
            {
                renderThread.Enqueue([&next, &outOfOrder, thread, i] {
                    outOfOrder += next[thread] == i ? 0u : 1u;
                    next[thread] = i + 1;
                });
            }
        });
    }
    for (std::thread& thread : threads)
    {
        thread.join();
    }
    renderThread.Flush();

    CHECK(outOfOrder == 0);
    for (const std::uint32_t count : next)
    {
        CHECK(count == kCommands);
    }
}

TEST_CASE("RenderThread::Flush waits for everything, also with a frame open")
{
    ProxyBuffer<int> values;
    int seen = 0;
    bool isDestroyed = false;
    RenderThread renderThread;

    const RenderFrame frame = renderThread.BeginFrame();
    std::shared_ptr<int> capture(new int(7), [&isDestroyed](const int* value) {
        isDestroyed = true;
        delete value;
    });
    renderThread.Enqueue([&seen, held = std::move(capture)] { seen = *held; });
    renderThread.Flush();
    CHECK(seen == 7);
    CHECK(isDestroyed);

    // The frame is still open.
    values.Write(frame) = 42;
    renderThread.EndFrame([&values, &seen, frame] { seen = values.Read(frame); });
    renderThread.Flush();
    CHECK(seen == 42);
}

TEST_CASE("RenderThread destructor runs what is queued, also what that queues, and drops an open frame")
{
    int count = 0;
    {
        Gate gate;
        std::atomic<bool> isOpen{false};
        std::thread opener;
        {
            RenderThread renderThread;
            renderThread.Enqueue([&gate] { gate.Wait(); });
            renderThread.BeginFrame();
            renderThread.EndFrame([&] {
                ++count;
                renderThread.Enqueue([&] {
                    ++count;
                    renderThread.Enqueue([&] { ++count; });
                });
            });
            renderThread.BeginFrame(); // Never ends.
            opener = OpenWhenBlocked(gate, isOpen);
        }
        opener.join();
    }
    CHECK(count == 3);
}

TEST_CASE("RenderThread asserts on misuse and stays usable")
{
    const ScopedAssertRecorder recorder;
    int frames = 0;
    RenderThread renderThread;

    renderThread.EndFrame([&frames] { ++frames; });
    CHECK(recorder.GetCount() == 1);

    const RenderFrame first = renderThread.BeginFrame();
    const RenderFrame again = renderThread.BeginFrame();
    CHECK(recorder.GetCount() == 2);
    CHECK(again.number == first.number);
    renderThread.EndFrame([&frames] { ++frames; });

    renderThread.Enqueue([&renderThread] { renderThread.Flush(); });
    renderThread.Flush();
    CHECK(recorder.GetCount() == 3);
    CHECK(frames == 1);
}

TEST_CASE("RenderThread lets the Game Thread run at most BufferCount - 1 frames ahead")
{
    for (const std::uint32_t bufferCount : {2u, 3u})
    {
        CAPTURE(bufferCount);
        const ScopedBufferCount scoped(static_cast<std::int32_t>(bufferCount));
        Gate gate;
        std::atomic<bool> isOpen{false};
        RenderThread renderThread;

        // These return with the first frame still rendering; a BeginFrame that blocked would hang the test.
        for (std::uint32_t i = 0; i < bufferCount; ++i)
        {
            const RenderFrame frame = renderThread.BeginFrame();
            CHECK(frame.slot < bufferCount);
            if (i == 0)
            {
                renderThread.EndFrame([&gate] { gate.Wait(); });
            }
            else
            {
                renderThread.EndFrame([] {});
            }
        }
        CHECK(renderThread.GetStats().completedFrames == 0);

        std::thread opener = OpenWhenBlocked(gate, isOpen);
        const RenderFrame blocked = renderThread.BeginFrame();
        CHECK(isOpen.load()); // It waited for the first frame.
        CHECK(renderThread.GetStats().completedFrames >= 1);
        CHECK(blocked.number == bufferCount + 1);
        renderThread.EndFrame([] {});
        opener.join();
    }
}

TEST_CASE("RenderThread applies a change of BufferCount in the next BeginFrame")
{
    const ScopedBufferCount scoped(3);
    Gate first;
    Gate second;
    std::atomic<bool> areOpen{false};
    RenderThread renderThread;

    renderThread.BeginFrame();
    renderThread.EndFrame([&first] { first.Wait(); });
    renderThread.BeginFrame();
    renderThread.EndFrame([&second] { second.Wait(); });
    renderThread.BeginFrame();
    renderThread.EndFrame([] {});

    // Three frames pending and only two buffers now: this one waits for two of them.
    ScopedBufferCount::Set(2);
    std::thread opener([&] {
        first.Open();
        std::this_thread::sleep_for(std::chrono::milliseconds(20));
        areOpen = true;
        second.Open();
    });
    const RenderFrame frame = renderThread.BeginFrame();
    CHECK(areOpen.load());
    CHECK(frame.slot < 2);
    CHECK(renderThread.GetStats().completedFrames >= 2);
    renderThread.EndFrame([] {});
    opener.join();

    // Out of range values are clamped.
    for (const std::int32_t value : {0, 100})
    {
        ScopedBufferCount::Set(value);
        for (int i = 0; i < 8; ++i)
        {
            CHECK(renderThread.BeginFrame().slot < RenderFrame::kMaxSlots);
            renderThread.EndFrame([] {});
        }
    }
}

TEST_CASE("RenderThread stress: proxies arrive whole while workers queue commands")
{
    constexpr std::uint64_t kFrames = 5000;
    constexpr std::uint32_t kWorkers = 3;
    constexpr std::uint64_t kMaxPendingCommands = 64;
    const ScopedBufferCount scoped(2);

    ProxyBuffer<std::vector<std::uint64_t>> proxies; // Before the thread that reads it.
    std::atomic<std::uint64_t> wrongProxies{0};
    std::atomic<std::uint64_t> wrongOrder{0};
    std::atomic<std::uint64_t> commands{0};
    std::uint64_t lastRendered = 0; // Render Thread only, until the Flush.
    std::atomic<bool> isDone{false};
    std::uint64_t queued = 0;
    {
        RenderThread renderThread;
        std::atomic<std::uint64_t> workerCommands{0};
        std::vector<std::thread> workers;
        for (std::uint32_t i = 0; i < kWorkers; ++i)
        {
            workers.emplace_back([&] {
                while (!isDone.load())
                {
                    // Bounded: faster producers than the consumer would otherwise grow the queue without end.
                    if (workerCommands.load() - commands.load() < kMaxPendingCommands)
                    {
                        ++workerCommands;
                        renderThread.Enqueue([&commands] { ++commands; });
                    }
                    std::this_thread::yield();
                }
            });
        }

        for (std::uint64_t i = 0; i < kFrames; ++i)
        {
            if (i % 500 == 0)
            {
                ScopedBufferCount::Set(i % 1000 == 0 ? 2 : 3);
            }
            const RenderFrame frame = renderThread.BeginFrame();
            std::vector<std::uint64_t>& values = proxies.Write(frame);
            values.clear();
            values.resize(1 + frame.number % 64, frame.number);
            renderThread.EndFrame([&, frame] {
                const std::vector<std::uint64_t>& read = proxies.Read(frame);
                bool isWhole = read.size() == 1 + frame.number % 64;
                for (const std::uint64_t value : read)
                {
                    isWhole = isWhole && value == frame.number;
                }
                wrongProxies += isWhole ? 0u : 1u;
                wrongOrder += frame.number == lastRendered + 1 ? 0u : 1u;
                lastRendered = frame.number;
            });
        }
        isDone = true;
        for (std::thread& worker : workers)
        {
            worker.join();
        }
        renderThread.Flush();
        queued = workerCommands.load();
        CHECK(renderThread.GetStats().completedFrames == kFrames);
    }
    CHECK(wrongProxies.load() == 0);
    CHECK(wrongOrder.load() == 0);
    CHECK(lastRendered == kFrames);
    CHECK(commands.load() == queued);
}
