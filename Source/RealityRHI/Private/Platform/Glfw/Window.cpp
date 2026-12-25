#include <RealityRHI/Platform/Window.h>

#include "Platform/Glfw/WindowImpl.h"
#include "Platform/Glfw/WindowSystemImpl.h"

#include <GLFW/glfw3.h>

#include <string>
#include <utility>

namespace reality::rhi
{

Window::Window(std::unique_ptr<Impl> impl) noexcept
    : m_impl(std::move(impl))
{
}

Window::~Window()
{
    // system is null if the WindowSystem was destroyed first, which it has already asserted.
    if (m_impl->system != nullptr)
    {
        m_impl->system->AssertOwnerThread();
    }
}

WindowId Window::GetId() const noexcept
{
    return m_impl->id;
}

Extent2D Window::GetSize() const
{
    m_impl->system->AssertOwnerThread();
    return m_impl->GetSize();
}

Extent2D Window::GetFramebufferSize() const
{
    m_impl->system->AssertOwnerThread();
    return m_impl->GetFramebufferSize();
}

float Window::GetContentScale() const
{
    m_impl->system->AssertOwnerThread();
    return m_impl->GetContentScale();
}

WindowMode Window::GetMode() const noexcept
{
    return m_impl->mode;
}

bool Window::IsFocused() const
{
    m_impl->system->AssertOwnerThread();
    return glfwGetWindowAttrib(m_impl->handle, GLFW_FOCUSED) == GLFW_TRUE;
}

bool Window::IsIconified() const
{
    m_impl->system->AssertOwnerThread();
    return glfwGetWindowAttrib(m_impl->handle, GLFW_ICONIFIED) == GLFW_TRUE;
}

void Window::SetTitle(std::string_view title)
{
    m_impl->system->AssertOwnerThread();
    glfwSetWindowTitle(m_impl->handle, std::string(title).c_str());
}

void Window::SetSize(Extent2D size)
{
    m_impl->system->AssertOwnerThread();
    m_impl->SetSize(size);
}

void Window::SetMode(WindowMode mode)
{
    m_impl->system->AssertOwnerThread();
    m_impl->SetMode(mode);
}

void Window::Show()
{
    m_impl->system->AssertOwnerThread();
    glfwShowWindow(m_impl->handle);
}

std::vector<std::filesystem::path> Window::TakeDroppedFiles()
{
    m_impl->system->AssertOwnerThread();
    return std::exchange(m_impl->droppedFiles, {});
}

void Window::RequestClose()
{
    m_impl->system->AssertOwnerThread();
    m_impl->system->PushEvent(m_impl->id, WindowEventType::CloseRequested);
}

} // namespace reality::rhi
