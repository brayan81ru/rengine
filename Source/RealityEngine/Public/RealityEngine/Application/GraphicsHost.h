#pragma once

#include <RealityEngine/Application/ApplicationStatus.h>

#include <memory>

namespace reality::rhi
{
class Device;
class FramesInFlight;
class Swapchain;
class Window;
class WindowSystem;
struct DeviceMessageCounters;
struct WindowDesc;
}

namespace reality::engine
{

// The window system, the device, one window and its swapchain, created and destroyed in order.
//
// Ownership: ApplicationHost. The counters must outlive it.
// Threads: created, destroyed and RecreateSwapchain on the main thread. The device, the swapchain and the frames belong to the
// Render Thread while there is one, see rendercore::RenderThread.
class GraphicsHost
{
public:
    // nullptr, with the reason logged; failure then has why.
    static std::unique_ptr<GraphicsHost> Create(const rhi::WindowDesc& window, rhi::DeviceMessageCounters& counters,
                                                ApplicationStatus& failure);
    ~GraphicsHost(); // Waits for the GPU.

    GraphicsHost(const GraphicsHost&) = delete;
    GraphicsHost& operator=(const GraphicsHost&) = delete;

    rhi::WindowSystem& GetWindowSystem() noexcept { return *m_windowSystem; }
    rhi::Device& GetDevice() noexcept { return *m_device; }
    rhi::Window& GetWindow() noexcept { return *m_window; }
    rhi::Swapchain& GetSwapchain() noexcept { return *m_swapchain; }
    rhi::FramesInFlight& GetFrames() noexcept { return *m_frames; }

    // After SwapchainStatus::SurfaceLost, with the Render Thread idle and without framebuffers of the previous one. false,
    // with the reason logged, if it fails.
    bool RecreateSwapchain();

private:
    GraphicsHost() noexcept;

    // Declaration order matters: they are destroyed in reverse order.
    std::unique_ptr<rhi::WindowSystem> m_windowSystem;
    std::unique_ptr<rhi::Device> m_device;
    std::unique_ptr<rhi::Window> m_window;
    std::unique_ptr<rhi::Swapchain> m_swapchain;
    std::unique_ptr<rhi::FramesInFlight> m_frames;
};

} // namespace reality::engine
