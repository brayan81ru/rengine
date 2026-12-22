#pragma once

#include <RealityRHI/Platform/Extent2D.h>
#include <RealityRHI/Swapchain/SwapchainStatus.h>

#include <nvrhi/nvrhi.h>

#include <cstdint>
#include <memory>

namespace reality::rhi
{

class Device;
class Window;

// The images of a window that can be drawn to and presented. Recreates itself when the window or a
// CVar changes. It does not limit how far the CPU runs ahead of the GPU: that is FramesInFlight, which
// also works without a window and is shared by all of them.
//
// A frame, with the order that matters for latency and correctness:
//
//   frames.Begin();                               // Waits for the GPU: read the input after it.
//   if (swapchain.BeginFrame(framebufferSize) == SwapchainStatus::Ready)
//   {
//       ... record and execute on the graphics queue, writing to GetBackBuffer() ...
//       swapchain.Present();
//   }
//   frames.End();                                 // After Present, to include its submission.
//
// CVars, read by every BeginFrame, so changes apply to the next frame:
// - r.Swapchain.VSync: a VSyncMode as an integer, clamped to the valid range. Defaults to On.
// - r.Swapchain.ImageCount: wanted images, limited to what the surface allows. Defaults to 3.
// - r.Swapchain.AcquireTimeout: milliseconds that BeginFrame waits for an image, at least 1. Defaults
//   to 250. Some window systems release no images while the window is hidden.
//
// Ownership: whoever created it. At most one for each window.
// Lifetime: the Device and the Window must outlive it.
// Threads: Create and the destructor on the main thread. The rest on the thread that submits to the
// Device, see its rules: the main thread now, the Render Thread once it exists. It must have finished
// with the object before it is destroyed.
class Swapchain
{
public:
    // Defined in a private header, for frame generation and latency reduction.
    struct Impl;

    // nullptr, with the reason logged, if the device cannot present to the window: created without a
    // WindowSystem, Headless, or without a usable format. The window may be minimized or hidden: the
    // images are created by the first BeginFrame that can.
    static std::unique_ptr<Swapchain> Create(Device& device, Window& window);

    // Only RealityRHI can call it. Use Create.
    explicit Swapchain(std::unique_ptr<Impl> impl) noexcept;

    // Waits for the GPU. Also correct between BeginFrame and Present, and after a final status.
    ~Swapchain();

    Swapchain(const Swapchain&) = delete;
    Swapchain& operator=(const Swapchain&) = delete;

    // Acquires the back buffer of this frame, after recreating the images if needed. Recreating waits
    // for the whole GPU. Blocks while no image is free.
    //
    // framebufferSize: the latest Window::GetFramebufferSize known, copied from the main thread. Empty
    // means Unavailable. It may be out of date: where the surface has a size, that one is used.
    //
    // Ready requires a call to Present before the next BeginFrame (asserted), even if nothing was
    // drawn. Any other status must not be followed by Present. After a final status it returns the
    // same one again.
    SwapchainStatus BeginFrame(Extent2D framebufferSize);

    // Queues the back buffer for the display once all the work submitted so far to the graphics queue
    // finishes. Everything that writes to the back buffer must have been executed by then.
    //
    // Never returns Unavailable. Ready does not guarantee that the user saw the frame: if the window
    // has just changed, it is dropped and the next BeginFrame recreates the images.
    SwapchainStatus Present();

    // Only between a BeginFrame that returned Ready and its Present (asserted). Its contents are
    // undefined until written: clear it or cover it whole.
    //
    // It can be a render target, a copy destination and the target of clearTextureFloat; not sampled
    // nor an UAV. Graphics queue only. NVRHI tracks its state, which is Present outside of command
    // lists: do not change that with setPermanentTextureState.
    nvrhi::ITexture* GetBackBuffer() const noexcept;

    // Format of the back buffers. Valid from Create, for creating pipelines early. It is sRGB: shaders
    // write linear values and the hardware encodes them.
    nvrhi::Format GetFormat() const noexcept;

    // Size of the back buffers in pixels, which may differ from the one given to BeginFrame. Empty
    // until the first Ready.
    Extent2D GetExtent() const noexcept;

    // Changes every time the images are recreated. Whoever keeps handles of back buffers, or
    // framebuffers made with them, compares it after BeginFrame and releases those of other
    // generations. Until then they hold memory; they must not be used.
    std::uint64_t GetGeneration() const noexcept;

    Impl& GetImpl() noexcept { return *m_impl; }

private:
    std::unique_ptr<Impl> m_impl;
};

} // namespace reality::rhi
