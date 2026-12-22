#pragma once

#include "SandboxExitCode.h"

#include <memory>

namespace reality::rhi
{
class Device;
class FramesInFlight;
class Swapchain;
class Window;
class WindowSystem;
struct DeviceMessageCounters;
} // namespace reality::rhi

namespace reality::sandbox
{

// The window system, the device, one window and its swapchain, created and destroyed in order.
//
// CVars, read once by Create: sys.Sandbox.Window.Width and .Height (screen coordinates) and
// sys.Sandbox.Window.Fullscreen.
//
// Threads: main thread. The counters must outlive it.
class GraphicsContext
{
public:
    // nullptr, with the reason logged; failure then tells which exit code to use.
    static std::unique_ptr<GraphicsContext> Create(rhi::DeviceMessageCounters& counters,
                                                   SandboxExitCode& failure);

    // Waits for the GPU.
    ~GraphicsContext();

    GraphicsContext(const GraphicsContext&) = delete;
    GraphicsContext& operator=(const GraphicsContext&) = delete;

    rhi::WindowSystem& GetWindowSystem() noexcept { return *m_windowSystem; }
    rhi::Device& GetDevice() noexcept { return *m_device; }
    rhi::Window& GetWindow() noexcept { return *m_window; }
    rhi::Swapchain& GetSwapchain() noexcept { return *m_swapchain; }
    rhi::FramesInFlight& GetFrames() noexcept { return *m_frames; }

    // After SwapchainStatus::SurfaceLost. false, with the reason logged, if it cannot be created.
    bool RecreateSwapchain();

private:
    GraphicsContext() noexcept;

    // Declaration order matters: they are destroyed in reverse order.
    std::unique_ptr<rhi::WindowSystem> m_windowSystem;
    std::unique_ptr<rhi::Device> m_device;
    std::unique_ptr<rhi::Window> m_window;
    std::unique_ptr<rhi::Swapchain> m_swapchain;
    std::unique_ptr<rhi::FramesInFlight> m_frames;
};

} // namespace reality::sandbox
