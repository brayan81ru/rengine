#pragma once

#include <RealityCore/Threading/TaskFunction.h>
#include <RealityRenderCore/RenderThread/RenderFrame.h>
#include <RealityRenderCore/RenderThread/RenderThreadStats.h>

#include <memory>

namespace reality::rendercore
{

// The thread that records and submits the frames, and its queue of commands. The Game Thread prepares a frame
// while this one renders an older one:
//
//   const RenderFrame frame = renderThread.BeginFrame(); // May block. Read the input after it.
//   ... update the game, and fill the ProxyBuffers with Write(frame) ...
//   renderThread.EndFrame([this, frame] { Render(frame); }); // Reads them with Read(frame).
//
// Everything runs in the order it was queued, one at a time, and no frame is skipped, so commands can assume
// that all the previous ones ran. What was written before queueing something is visible to it.
//
// CVar r.RenderThread.BufferCount, read by every BeginFrame: copies of the data shared by both threads, clamped
// to [2, RenderFrame::kMaxSlots]. Defaults to 2. With 2 the Game Thread is at most one frame ahead of the one
// being rendered; with 3, two: it absorbs longer irregular frames, for one more frame of latency.
//
// How long the Game Thread blocks: BeginFrame only waits for the oldest frame that has not ended, so never
// longer than the Render Thread takes for one frame and the commands queued before it. The exception is the
// first BeginFrame after lowering the CVar, which may wait for two.
//
// What belongs to each thread:
// - Render Thread: everything that submits to the rhi::Device or records the frame, see their rules. That is
//   FramesInFlight, Swapchain, BindlessTables::BeginFrame, the graph and PipelineLibrary.
// - Game Thread, which is the main one: windows, events and input, also CVarRegistry::DispatchChanges. The
//   Render Thread receives the size of the framebuffer as part of the frame.
// - To create or destroy on the main thread something that the Render Thread uses, such as a Swapchain after
//   SwapchainStatus::SurfaceLost, call Flush first.
//
// The Render Thread must never wait for the Game Thread, which may be waiting for it: it leaves its results in
// atomics, and the Game Thread looks at them in a later frame.
//
// Ownership: the application; one is enough. It owns the thread and what is queued.
// Lifetime: everything that the commands use must outlive it or be used only before a Flush.
// Threads: created, destroyed and used from the Game Thread. Enqueue and IsCurrent are safe from any thread.
//
// Commands must not throw: an escaping exception terminates the process.
class RenderThread
{
public:
    // Starts the thread. Throws std::system_error if it cannot.
    RenderThread();

    // Runs everything that is queued, also what that queues, and joins. A frame without its EndFrame is dropped.
    // No other thread may use the object meanwhile.
    ~RenderThread();

    RenderThread(const RenderThread&) = delete;
    RenderThread& operator=(const RenderThread&) = delete;

    // Starts a frame, with a slot that the Render Thread no longer reads. Blocks while there is none.
    RenderFrame BeginFrame();

    // Queues the frame, and returns at once. Required after each BeginFrame (asserted), even if there is
    // nothing to draw. The slot is free again when render has ended and has been destroyed.
    void EndFrame(core::TaskFunction render);

    // Queues a command that is not the frame itself, such as creating or releasing something. It runs before
    // the frame that is open, if any. It must not read a ProxyBuffer, whose data may be still changing.
    //
    // Never blocks. From the Render Thread, it runs after what is already queued. From other threads, its place
    // relative to the frames is only the one of the time of the call.
    void Enqueue(core::TaskFunction command);

    // Blocks until everything queued until now has run. Afterwards, until the next Enqueue or EndFrame of any
    // thread, this thread may use what belongs to the Render Thread. Not for every frame: it loses the
    // parallelism. A frame that is open stays open. Never from the Render Thread (asserted).
    //
    // It does not wait for the GPU.
    void Flush();

    // Whether the caller is the Render Thread.
    bool IsCurrent() const noexcept;

    RenderThreadStats GetStats() const noexcept;

private:
    struct Impl;
    std::unique_ptr<Impl> m_impl;
};

} // namespace reality::rendercore
