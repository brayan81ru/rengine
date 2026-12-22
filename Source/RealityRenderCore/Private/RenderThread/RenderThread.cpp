#include <RealityRenderCore/RenderThread/RenderThread.h>

#include <RealityCore/Assert/Assert.h>
#include <RealityCore/CVar/CVar.h>

#include <algorithm>
#include <array>
#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <mutex>
#include <thread>
#include <utility>
#include <vector>

namespace reality::rendercore
{

namespace
{

core::CVar<std::int32_t> CVarBufferCount("r.RenderThread.BufferCount", 2,
                                         "Copies of the data shared with the Render Thread: 2 or 3.");

constexpr std::int32_t kMinBufferCount = 2;
constexpr std::int32_t kNoSlot = -1;

struct Command
{
    core::TaskFunction function;
    std::int32_t slot = kNoSlot; // The one that a frame frees.
};

} // namespace

struct RenderThread::Impl
{
    mutable std::mutex mutex;
    std::condition_variable workAvailable; // The Render Thread waits on it.
    std::condition_variable workDone;      // The Game Thread waits on it.

    // Protected by the mutex.
    std::vector<Command> queue;
    std::uint64_t queuedCommands = 0;
    std::uint64_t executedCommands = 0;
    std::array<bool, RenderFrame::kMaxSlots> isSlotBusy{};
    std::uint32_t busySlots = 0;
    RenderThreadStats stats;
    bool isStopping = false;

    // Game Thread only.
    RenderFrame frame; // The last one that began.
    bool isFrameOpen = false;

    std::thread::id threadId;
    std::thread thread;

    void Push(Command command)
    {
        {
            const std::scoped_lock lock(mutex);
            queue.push_back(std::move(command));
            ++queuedCommands;
        }
        workAvailable.notify_one();
    }

    // The whole queue is taken at once, so both vectors keep their memory and, once grown, nothing is
    // allocated. What is queued meanwhile runs after it.
    void Run()
    {
        std::vector<Command> batch;
        for (;;)
        {
            {
                std::unique_lock lock(mutex);
                workAvailable.wait(lock, [this] { return isStopping || !queue.empty(); });
                if (queue.empty())
                {
                    return;
                }
                batch.swap(queue);
            }
            for (Command& command : batch)
            {
                command.function();
                command.function = core::TaskFunction{}; // Before anyone learns that it has run.
                {
                    const std::scoped_lock lock(mutex);
                    ++executedCommands;
                    if (command.slot != kNoSlot)
                    {
                        isSlotBusy[static_cast<std::size_t>(command.slot)] = false;
                        --busySlots;
                        ++stats.completedFrames;
                    }
                }
                workDone.notify_all();
            }
            batch.clear();
        }
    }
};

RenderThread::RenderThread()
    : m_impl(std::make_unique<Impl>())
{
    m_impl->thread = std::thread([impl = m_impl.get()] { impl->Run(); });
    // Commands read it, and they can only be queued from here on.
    m_impl->threadId = m_impl->thread.get_id();
}

RenderThread::~RenderThread()
{
    {
        const std::scoped_lock lock(m_impl->mutex);
        m_impl->isStopping = true;
    }
    m_impl->workAvailable.notify_one();
    m_impl->thread.join();
}

RenderFrame RenderThread::BeginFrame()
{
    Impl& impl = *m_impl;
    REALITY_ASSERT_MSG(!IsCurrent(), "BeginFrame on the Render Thread");
    REALITY_ASSERT_MSG(!impl.isFrameOpen, "BeginFrame without EndFrame");
    if (IsCurrent() || impl.isFrameOpen)
    {
        return impl.frame;
    }

    const auto bufferCount = static_cast<std::uint32_t>(std::clamp(
        CVarBufferCount.Get(), kMinBufferCount, static_cast<std::int32_t>(RenderFrame::kMaxSlots)));

    const auto start = std::chrono::steady_clock::now();
    std::unique_lock lock(impl.mutex);
    impl.workDone.wait(lock, [&] { return impl.busySlots < bufferCount; });
    impl.stats.lastWaitMilliseconds =
        std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count();

    // With fewer busy slots than buffers, one of the first bufferCount is free. They are taken in turns.
    std::uint32_t slot = (impl.frame.slot + 1) % bufferCount;
    while (impl.isSlotBusy[slot])
    {
        slot = (slot + 1) % bufferCount;
    }
    impl.isSlotBusy[slot] = true;
    ++impl.busySlots;

    impl.frame = {impl.frame.number + 1, slot};
    impl.isFrameOpen = true;
    return impl.frame;
}

void RenderThread::EndFrame(core::TaskFunction render)
{
    Impl& impl = *m_impl;
    REALITY_ASSERT_MSG(impl.isFrameOpen, "EndFrame without BeginFrame");
    if (!impl.isFrameOpen)
    {
        return;
    }
    impl.isFrameOpen = false;
    {
        const std::scoped_lock lock(impl.mutex);
        ++impl.stats.submittedFrames;
    }
    impl.Push({std::move(render), static_cast<std::int32_t>(impl.frame.slot)});
}

void RenderThread::Enqueue(core::TaskFunction command)
{
    m_impl->Push({std::move(command), kNoSlot});
}

void RenderThread::Flush()
{
    Impl& impl = *m_impl;
    REALITY_ASSERT_MSG(!IsCurrent(), "Flush on the Render Thread");
    if (IsCurrent())
    {
        return;
    }
    std::unique_lock lock(impl.mutex);
    const std::uint64_t target = impl.queuedCommands;
    impl.workDone.wait(lock, [&] { return impl.executedCommands >= target; });
}

bool RenderThread::IsCurrent() const noexcept
{
    return std::this_thread::get_id() == m_impl->threadId;
}

RenderThreadStats RenderThread::GetStats() const noexcept
{
    const std::scoped_lock lock(m_impl->mutex);
    return m_impl->stats;
}

} // namespace reality::rendercore
