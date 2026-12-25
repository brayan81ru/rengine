#include <RealityEngine/Application/GraphicsHost.h>

#include <RealityRHI/Device/Device.h>
#include <RealityRHI/Device/DeviceDesc.h>
#include <RealityRHI/Platform/Window.h>
#include <RealityRHI/Platform/WindowDesc.h>
#include <RealityRHI/Platform/WindowSystem.h>
#include <RealityRHI/Swapchain/FramesInFlight.h>
#include <RealityRHI/Swapchain/Swapchain.h>

namespace reality::engine
{

GraphicsHost::GraphicsHost() noexcept = default;

GraphicsHost::~GraphicsHost()
{
    if (m_device)
    {
        m_device->WaitIdle();
    }
}

std::unique_ptr<GraphicsHost> GraphicsHost::Create(const rhi::WindowDesc& window, rhi::DeviceMessageCounters& counters,
                                                   ApplicationStatus& failure)
{
    std::unique_ptr<GraphicsHost> host(new GraphicsHost());
    host->m_windowSystem = rhi::WindowSystem::Create();
    if (!host->m_windowSystem)
    {
        failure = ApplicationStatus::Unsupported;
        return nullptr;
    }

    rhi::DeviceDesc deviceDesc;
    deviceDesc.windowSystem = host->m_windowSystem.get();
    deviceDesc.messageCounters = &counters;
    rhi::DeviceCreateStatus status = rhi::DeviceCreateStatus::Failed;
    host->m_device = rhi::Device::Create(deviceDesc, &status);
    if (!host->m_device)
    {
        failure = status == rhi::DeviceCreateStatus::Failed ? ApplicationStatus::Failure
                                                            : ApplicationStatus::Unsupported;
        return nullptr;
    }

    failure = ApplicationStatus::Failure;
    host->m_window = host->m_windowSystem->OpenWindow(window);
    if (!host->m_window || !host->RecreateSwapchain())
    {
        return nullptr;
    }
    host->m_frames = std::make_unique<rhi::FramesInFlight>(*host->m_device);
    return host;
}

bool GraphicsHost::RecreateSwapchain()
{
    m_swapchain.reset(); // At most one for each window.
    m_swapchain = rhi::Swapchain::Create(*m_device, *m_window);
    return m_swapchain != nullptr;
}

} // namespace reality::engine
