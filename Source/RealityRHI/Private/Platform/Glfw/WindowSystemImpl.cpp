#include "Platform/Glfw/WindowSystemImpl.h"

#include "Platform/Glfw/WindowImpl.h"
#include "RhiLogCategories.h"

#include <RealityCore/Assert/Assert.h>
#include <RealityCore/Log/Log.h>

#include <GLFW/glfw3.h>

#include <algorithm>
#include <atomic>

namespace reality::rhi
{

namespace
{

std::atomic<bool> g_isLibraryInUse{false};

void OnGlfwError(int code, const char* description)
{
    REALITY_LOG(LogRHI, Error, "GLFW error {:#x}: {}", code, description);
}

} // namespace

bool WindowSystem::Impl::Initialize(WindowPlatform requested)
{
    if (g_isLibraryInUse.exchange(true))
    {
        REALITY_LOG(LogRHI, Error, "Only one WindowSystem can exist at a time");
        return false;
    }

    glfwSetErrorCallback(&OnGlfwError);
    // Init hints outlive glfwTerminate, so every one that matters is set every time.
    glfwInitHint(GLFW_PLATFORM,
                 requested == WindowPlatform::Headless ? GLFW_PLATFORM_NULL : GLFW_ANY_PLATFORM);
    // Paths are resolved by RealityCore: GLFW must not change the working directory on macOS.
    glfwInitHint(GLFW_COCOA_CHDIR_RESOURCES, GLFW_FALSE);

    if (glfwInit() != GLFW_TRUE)
    {
        REALITY_LOG(LogRHI, Error, "The window system could not be initialized");
        g_isLibraryInUse = false;
        return false;
    }

    platform = requested;
    m_isInitialized = true;
    return true;
}

WindowSystem::Impl::~Impl()
{
    if (!m_isInitialized)
    {
        return;
    }

    AssertOwnerThread();
    REALITY_ASSERT_MSG(m_windows.empty(), "Windows must be destroyed before their WindowSystem");
    // Windows that are still alive become empty, so that destroying them later is harmless.
    while (!m_windows.empty())
    {
        m_windows.back()->Close();
    }

    glfwTerminate();
    g_isLibraryInUse = false;
}

void WindowSystem::Impl::PushEvent(WindowId window, WindowEventType type) noexcept
{
    try
    {
        m_pending.push_back({window, type});
    }
    catch (...)
    {
        REALITY_LOG(LogRHI, Error, "A window event was lost: out of memory");
    }
}

std::span<const WindowEvent> WindowSystem::Impl::PollEvents()
{
    AssertOwnerThread();
    glfwPollEvents();

    // Compared after polling instead of trusting callbacks: not every platform reports every change.
    for (Window::Impl* window : m_windows)
    {
        window->ReportFramebufferResize();
    }

    m_delivered.clear();
    m_delivered.swap(m_pending);
    return m_delivered;
}

void WindowSystem::Impl::Register(Window::Impl& window)
{
    m_windows.push_back(&window);
}

void WindowSystem::Impl::Unregister(Window::Impl& window) noexcept
{
    std::erase(m_windows, &window);
    std::erase_if(m_pending, [id = window.id](const WindowEvent& event) { return event.window == id; });
}

void WindowSystem::Impl::AssertOwnerThread() const
{
    REALITY_ASSERT_MSG(std::this_thread::get_id() == m_ownerThread,
                       "Windows can only be used from the main thread");
}

} // namespace reality::rhi
