#pragma once

#include <RealityRHI/Platform/Extent2D.h>
#include <RealityRHI/Platform/WindowId.h>
#include <RealityRHI/Platform/WindowMode.h>

#include <filesystem>
#include <memory>
#include <string_view>
#include <vector>

namespace reality::rhi
{

// A window of the operating system. Created by WindowSystem::OpenWindow.
//
// Ownership: whoever opened it. Destroying the object closes the window.
// Lifetime: the WindowSystem must outlive it. It must outlive its Vulkan surface and swapchain, so
// the GPU and the Render Thread must be done with them before it is destroyed.
// Threads: main thread only (the Game Thread), destructor included. Other threads receive copies of
// what they need, such as the framebuffer size.
//
// Changes may be applied asynchronously by the window system: read the state back after
// WindowSystem::PollEvents instead of assuming the requested one.
class Window
{
public:
    // Defined in a private header: gives RealityRHI access to the native window without exposing it.
    struct Impl;

    // Only RealityRHI can call it. Use WindowSystem::OpenWindow.
    explicit Window(std::unique_ptr<Impl> impl) noexcept;
    ~Window();

    Window(const Window&) = delete;
    Window& operator=(const Window&) = delete;

    WindowId GetId() const noexcept;

    // Client area in screen coordinates, the unit of cursor positions.
    Extent2D GetSize() const;

    // Client area in pixels: the size for the swapchain. It differs from GetSize on high density
    // displays. Empty while iconified on some platforms: do not render then.
    Extent2D GetFramebufferSize() const;

    // The scale that the system has for the display of the window: 1.5 for 150 %. It changes when the window moves to
    // another one. Not the ratio of GetFramebufferSize to GetSize, which is 1 in Windows whatever the scale. 1 if it is
    // not known; always positive.
    float GetContentScale() const;

    WindowMode GetMode() const noexcept;
    bool IsFocused() const;

    // Always false on Wayland.
    bool IsIconified() const;

    // title is UTF-8.
    void SetTitle(std::string_view title);

    // In screen coordinates; must not be empty. In fullscreen it only changes the size used when
    // returning to windowed mode.
    void SetSize(Extent2D size);

    // Fullscreen uses the monitor that contains most of the window, or the primary one if the
    // platform does not tell where the window is. Windowed restores the previous size and, where
    // the platform allows it, position. No effect if the mode is already the current one.
    void SetMode(WindowMode mode);

    void Show();

    // Makes the next PollEvents report CloseRequested, as if the user had asked for it.
    void RequestClose();

    // What was dropped on the window since the previous call, see WindowEventType::FilesDropped. The paths are of the
    // user and untrusted. Headless never gets any.
    std::vector<std::filesystem::path> TakeDroppedFiles();

    Impl& GetImpl() noexcept { return *m_impl; }

private:
    std::unique_ptr<Impl> m_impl;
};

} // namespace reality::rhi
