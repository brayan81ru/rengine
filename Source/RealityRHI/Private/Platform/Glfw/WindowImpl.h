#pragma once

#include <RealityRHI/Platform/Window.h>
#include <RealityRHI/Platform/WindowSystem.h>

#include <filesystem>
#include <optional>
#include <vector>

struct GLFWwindow;

namespace reality::rhi
{

struct WindowDesc;

// A GLFW window and the state GLFW does not keep for us.
struct Window::Impl
{
    struct Position
    {
        int x = 0;
        int y = 0;
    };

    explicit Impl(WindowSystem::Impl& owner) noexcept;
    ~Impl();

    Impl(const Impl&) = delete;
    Impl& operator=(const Impl&) = delete;

    // false, with the reason logged, if the window cannot be created.
    bool Open(const WindowDesc& desc);
    // Destroys the native window and detaches from the system. Safe to call twice.
    void Close() noexcept;

    Extent2D GetSize() const;
    Extent2D GetFramebufferSize() const;
    float GetContentScale() const;
    void SetSize(Extent2D size);
    void SetMode(WindowMode requested);

    // Pushes FramebufferResized if the size differs from the last one reported.
    void ReportFramebufferResize() noexcept;

    WindowSystem::Impl* system = nullptr;
    GLFWwindow* handle = nullptr;
    WindowId id = WindowId::Invalid;
    WindowMode mode = WindowMode::Windowed;
    std::vector<std::filesystem::path> droppedFiles{}; // Until Window::TakeDroppedFiles.

private:
    void EnterFullscreen();
    void LeaveFullscreen();

    // What LeaveFullscreen restores. No position if the window has never been on screen in windowed
    // mode or the platform does not tell it.
    Extent2D m_windowedSize;
    std::optional<Position> m_windowedPosition;
    Extent2D m_reportedFramebufferSize;
};

} // namespace reality::rhi
