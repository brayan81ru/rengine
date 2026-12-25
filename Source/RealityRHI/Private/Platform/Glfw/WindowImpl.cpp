#include "Platform/Glfw/WindowImpl.h"

#include "Platform/Glfw/MonitorSelection.h"
#include "Platform/Glfw/WindowSystemImpl.h"
#include "RhiLogCategories.h"

#include <RealityRHI/Platform/WindowDesc.h>

#include <RealityCore/Assert/Assert.h>
#include <RealityCore/Log/Log.h>
#include <RealityCore/Platform/Paths.h>

#include <GLFW/glfw3.h>

#include <atomic>
#include <cmath>
#include <cstdint>
#include <limits>

namespace reality::rhi
{

namespace
{

// Never reused while the process runs, even across window systems.
std::atomic<std::uint32_t> g_nextWindowId{1};

bool IsValidSize(Extent2D size) noexcept
{
    constexpr auto kMax = static_cast<std::uint32_t>(std::numeric_limits<int>::max());
    return !size.IsEmpty() && size.width <= kMax && size.height <= kMax;
}

Extent2D ToExtent(int width, int height) noexcept
{
    return {static_cast<std::uint32_t>(width), static_cast<std::uint32_t>(height)};
}

Window::Impl& ImplOf(GLFWwindow* handle) noexcept
{
    return *static_cast<Window::Impl*>(glfwGetWindowUserPointer(handle));
}

void Push(GLFWwindow* handle, WindowEventType type) noexcept
{
    Window::Impl& window = ImplOf(handle);
    window.system->PushEvent(window.id, type);
}

void OnClose(GLFWwindow* handle)
{
    Push(handle, WindowEventType::CloseRequested);
}

GlfwInputSource& InputOf(GLFWwindow* handle) noexcept
{
    return ImplOf(handle).system->GetInputSource();
}

void OnFocus(GLFWwindow* handle, int focused)
{
    Push(handle, focused == GLFW_TRUE ? WindowEventType::FocusGained : WindowEventType::FocusLost);
    InputOf(handle).OnFocus(ImplOf(handle), focused == GLFW_TRUE);
}

void OnIconify(GLFWwindow* handle, int iconified)
{
    Push(handle, iconified == GLFW_TRUE ? WindowEventType::Iconified : WindowEventType::Restored);
}

void OnKey(GLFWwindow* handle, int key, int /*scancode*/, int action, int /*mods*/)
{
    InputOf(handle).OnKey(key, action);
}

void OnChar(GLFWwindow* handle, unsigned int codepoint)
{
    InputOf(handle).OnText(static_cast<char32_t>(codepoint));
}

void OnMouseButton(GLFWwindow* handle, int button, int action, int /*mods*/)
{
    InputOf(handle).OnMouseButton(button, action);
}

void OnCursorPos(GLFWwindow* handle, double x, double y)
{
    InputOf(handle).OnMouseMove(ImplOf(handle), x, y);
}

void OnScroll(GLFWwindow* handle, double x, double y)
{
    InputOf(handle).OnScroll(x, y);
}

void OnDrop(GLFWwindow* handle, int count, const char** paths)
{
    Window::Impl& window = ImplOf(handle);
    try
    {
        const bool isReported = !window.droppedFiles.empty();
        for (int i = 0; i < count; ++i)
        {
            // GLFW gives UTF-8 on every platform.
            if (auto path = core::Paths::FromUtf8(paths[i]))
            {
                window.droppedFiles.push_back(std::move(*path));
            }
        }
        if (!isReported && !window.droppedFiles.empty())
        {
            Push(handle, WindowEventType::FilesDropped);
        }
    }
    catch (...)
    {
        REALITY_LOG(LogRHI, Error, "The dropped files were lost: out of memory");
    }
}

} // namespace

Window::Impl::Impl(WindowSystem::Impl& owner) noexcept
    : system(&owner)
    , id(static_cast<WindowId>(g_nextWindowId.fetch_add(1, std::memory_order_relaxed)))
{
}

Window::Impl::~Impl()
{
    Close();
}

bool Window::Impl::Open(const WindowDesc& desc)
{
    if (!IsValidSize(desc.size))
    {
        REALITY_LOG(LogRHI, Error, "Invalid window size {}x{}", desc.size.width, desc.size.height);
        return false;
    }

    system->Register(*this);

    glfwDefaultWindowHints();
    // Vulkan presents the window: no OpenGL context.
    glfwWindowHint(GLFW_CLIENT_API, GLFW_NO_API);
    // Losing the focus must not minimize a fullscreen window (second monitor, overlays).
    glfwWindowHint(GLFW_AUTO_ICONIFY, GLFW_FALSE);
    glfwWindowHint(GLFW_RESIZABLE, desc.resizable ? GLFW_TRUE : GLFW_FALSE);
    // Shown below, once the callbacks are installed, so that no event is missed.
    glfwWindowHint(GLFW_VISIBLE, GLFW_FALSE);

    handle = glfwCreateWindow(static_cast<int>(desc.size.width), static_cast<int>(desc.size.height),
                              desc.title.c_str(), nullptr, nullptr);
    if (handle == nullptr)
    {
        REALITY_LOG(LogRHI, Error, "The window \"{}\" could not be created", desc.title);
        return false;
    }

    glfwSetWindowUserPointer(handle, this);
    glfwSetWindowCloseCallback(handle, &OnClose);
    glfwSetWindowFocusCallback(handle, &OnFocus);
    glfwSetWindowIconifyCallback(handle, &OnIconify);
    glfwSetKeyCallback(handle, &OnKey);
    glfwSetCharCallback(handle, &OnChar);
    glfwSetMouseButtonCallback(handle, &OnMouseButton);
    glfwSetCursorPosCallback(handle, &OnCursorPos);
    glfwSetScrollCallback(handle, &OnScroll);
    glfwSetDropCallback(handle, &OnDrop);
    system->GetInputSource().OnWindowOpened(*this);
    system->GetCursor().OnWindowOpened(*this);

    m_windowedSize = desc.size;
    if (desc.mode == WindowMode::Fullscreen)
    {
        EnterFullscreen();
        // The position of a window that was never shown is not meaningful on every platform.
        m_windowedPosition.reset();
    }
    // A fullscreen window is already visible, even if it was asked to be hidden.
    if (desc.visible && mode == WindowMode::Windowed)
    {
        glfwShowWindow(handle);
    }

    m_reportedFramebufferSize = GetFramebufferSize();
    return true;
}

void Window::Impl::Close() noexcept
{
    if (system == nullptr)
    {
        return;
    }

    if (handle != nullptr)
    {
        system->GetInputSource().OnWindowClosing(*this);
        // GLFW clears the callbacks before destroying, so no event is produced from here.
        glfwDestroyWindow(handle);
        handle = nullptr;
    }
    system->Unregister(*this);
    system = nullptr;
}

Extent2D Window::Impl::GetSize() const
{
    int width = 0;
    int height = 0;
    glfwGetWindowSize(handle, &width, &height);
    return ToExtent(width, height);
}

Extent2D Window::Impl::GetFramebufferSize() const
{
    int width = 0;
    int height = 0;
    glfwGetFramebufferSize(handle, &width, &height);
    return ToExtent(width, height);
}

float Window::Impl::GetContentScale() const
{
    float x = 0.0f;
    float y = 0.0f;
    // Both are the same in every supported system.
    glfwGetWindowContentScale(handle, &x, &y);
    return std::isfinite(x) && x > 0.0f ? x : 1.0f;
}

void Window::Impl::SetSize(Extent2D size)
{
    REALITY_ASSERT_MSG(IsValidSize(size), "Window sizes must not be empty");
    if (!IsValidSize(size))
    {
        return;
    }

    if (mode == WindowMode::Fullscreen)
    {
        m_windowedSize = size;
        return;
    }
    glfwSetWindowSize(handle, static_cast<int>(size.width), static_cast<int>(size.height));
}

void Window::Impl::SetMode(WindowMode requested)
{
    if (requested == mode)
    {
        return;
    }

    // A minimized window has no meaningful size or position to save or restore.
    if (glfwGetWindowAttrib(handle, GLFW_ICONIFIED) == GLFW_TRUE)
    {
        glfwRestoreWindow(handle);
    }

    if (requested == WindowMode::Fullscreen)
    {
        EnterFullscreen();
    }
    else
    {
        LeaveFullscreen();
    }
}

void Window::Impl::EnterFullscreen()
{
    GLFWmonitor* const monitor = SelectMonitor(handle);
    const GLFWvidmode* const video = monitor != nullptr ? glfwGetVideoMode(monitor) : nullptr;
    if (video == nullptr)
    {
        REALITY_LOG(LogRHI, Warning, "No monitor available for fullscreen: the window stays windowed");
        return;
    }

    const Extent2D size = GetSize();
    if (!size.IsEmpty())
    {
        m_windowedSize = size;
    }
    // Wayland does not tell where windows are.
    if (glfwGetPlatform() != GLFW_PLATFORM_WAYLAND)
    {
        Position position;
        glfwGetWindowPos(handle, &position.x, &position.y);
        m_windowedPosition = position;
    }

    const bool wasHidden = glfwGetWindowAttrib(handle, GLFW_VISIBLE) != GLFW_TRUE;
    // The current video mode of the monitor, so that it does not change.
    glfwSetWindowMonitor(handle, monitor, 0, 0, video->width, video->height, video->refreshRate);
    mode = WindowMode::Fullscreen;
    // Fullscreen windows are always visible, but not every platform shows a hidden one when it
    // changes mode, and glfwShowWindow ignores fullscreen windows. Focusing it does both.
    if (wasHidden)
    {
        glfwFocusWindow(handle);
    }
}

void Window::Impl::LeaveFullscreen()
{
    const Position position =
        m_windowedPosition.value_or(CenteredPosition(glfwGetWindowMonitor(handle), m_windowedSize));
    glfwSetWindowMonitor(handle, nullptr, position.x, position.y,
                         static_cast<int>(m_windowedSize.width),
                         static_cast<int>(m_windowedSize.height), GLFW_DONT_CARE);
    mode = WindowMode::Windowed;
}

void Window::Impl::ReportFramebufferResize() noexcept
{
    const Extent2D size = GetFramebufferSize();
    if (size != m_reportedFramebufferSize)
    {
        m_reportedFramebufferSize = size;
        system->PushEvent(id, WindowEventType::FramebufferResized);
    }
}

} // namespace reality::rhi
