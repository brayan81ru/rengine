#pragma once

#include "EditorExitCode.h"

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

namespace reality::editorapp
{

// The window system, the device, the only window and its swapchain, created and destroyed in order.
//
// CVars, read once by Create: sys.Editor.Window.Width and .Height, in screen coordinates. Default to 1920 and 1080.
//
// Threads: main thread. The counters must outlive it.
class EditorGraphics
{
public:
    // nullptr, with the reason logged; failure then tells which exit code to use.
    static std::unique_ptr<EditorGraphics> Create(rhi::DeviceMessageCounters& counters, EditorExitCode& failure);
    ~EditorGraphics(); // Waits for the GPU.

    EditorGraphics(const EditorGraphics&) = delete;
    EditorGraphics& operator=(const EditorGraphics&) = delete;

    rhi::WindowSystem& GetWindowSystem() noexcept { return *m_windowSystem; }
    rhi::Device& GetDevice() noexcept { return *m_device; }
    rhi::Window& GetWindow() noexcept { return *m_window; }
    rhi::Swapchain& GetSwapchain() noexcept { return *m_swapchain; }
    rhi::FramesInFlight& GetFrames() noexcept { return *m_frames; }

    // After SwapchainStatus::SurfaceLost, with the Render Thread idle. false, with the reason logged, if it fails.
    bool RecreateSwapchain();

private:
    EditorGraphics() noexcept;

    // Declaration order matters: they are destroyed in reverse order.
    std::unique_ptr<rhi::WindowSystem> m_windowSystem;
    std::unique_ptr<rhi::Device> m_device;
    std::unique_ptr<rhi::Window> m_window;
    std::unique_ptr<rhi::Swapchain> m_swapchain;
    std::unique_ptr<rhi::FramesInFlight> m_frames;
};

} // namespace reality::editorapp
