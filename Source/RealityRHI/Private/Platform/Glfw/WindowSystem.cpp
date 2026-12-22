#include <RealityRHI/Platform/WindowSystem.h>

#include "Platform/Glfw/WindowImpl.h"
#include "Platform/Glfw/WindowSystemImpl.h"

#include <RealityRHI/Platform/WindowDesc.h>

#include <utility>

namespace reality::rhi
{

std::unique_ptr<WindowSystem> WindowSystem::Create(WindowPlatform platform)
{
    auto impl = std::make_unique<Impl>();
    if (!impl->Initialize(platform))
    {
        return nullptr;
    }
    return std::make_unique<WindowSystem>(std::move(impl));
}

WindowSystem::WindowSystem(std::unique_ptr<Impl> impl) noexcept
    : m_impl(std::move(impl))
{
}

WindowSystem::~WindowSystem() = default;

WindowPlatform WindowSystem::GetPlatform() const noexcept
{
    return m_impl->platform;
}

std::unique_ptr<Window> WindowSystem::OpenWindow(const WindowDesc& desc)
{
    m_impl->AssertOwnerThread();
    auto window = std::make_unique<Window::Impl>(*m_impl);
    if (!window->Open(desc))
    {
        return nullptr;
    }
    return std::make_unique<Window>(std::move(window));
}

std::span<const WindowEvent> WindowSystem::PollEvents()
{
    return m_impl->PollEvents();
}

core::IInputSource& WindowSystem::GetInputSource() noexcept
{
    return m_impl->GetInputSource();
}

core::IClipboard& WindowSystem::GetClipboard() noexcept
{
    return m_impl->GetClipboard();
}

core::ICursor& WindowSystem::GetCursor() noexcept
{
    return m_impl->GetCursor();
}

} // namespace reality::rhi
