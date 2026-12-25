#include "EditorGraphics.h"

#include <RealityCore/CVar/CVar.h>
#include <RealityRHI/Device/Device.h>
#include <RealityRHI/Device/DeviceDesc.h>
#include <RealityRHI/Platform/Window.h>
#include <RealityRHI/Platform/WindowDesc.h>
#include <RealityRHI/Platform/WindowSystem.h>
#include <RealityRHI/Swapchain/FramesInFlight.h>
#include <RealityRHI/Swapchain/Swapchain.h>

#include <algorithm>
#include <cstdint>

namespace reality::editorapp
{

namespace
{

core::CVar<std::int32_t> CVarWidth("sys.Editor.Window.Width", 1920, "Initial width of the window.",
                                   core::CVarFlags::StartupOnly);
core::CVar<std::int32_t> CVarHeight("sys.Editor.Window.Height", 1080, "Initial height of the window.",
                                    core::CVarFlags::StartupOnly);

constexpr std::int32_t kMinSide = 64;
constexpr std::int32_t kMaxSide = 16384;

std::uint32_t Side(std::int32_t value) noexcept
{
    return static_cast<std::uint32_t>(std::clamp(value, kMinSide, kMaxSide));
}

} // namespace

EditorGraphics::EditorGraphics() noexcept = default;

EditorGraphics::~EditorGraphics()
{
    if (m_device)
    {
        m_device->WaitIdle();
    }
}

std::unique_ptr<EditorGraphics> EditorGraphics::Create(rhi::DeviceMessageCounters& counters,
                                                         EditorExitCode& failure)
{
    std::unique_ptr<EditorGraphics> context(new EditorGraphics());
    context->m_windowSystem = rhi::WindowSystem::Create();
    if (!context->m_windowSystem)
    {
        failure = EditorExitCode::Unsupported;
        return nullptr;
    }

    rhi::DeviceDesc deviceDesc;
    deviceDesc.windowSystem = context->m_windowSystem.get();
    deviceDesc.messageCounters = &counters;
    rhi::DeviceCreateStatus status = rhi::DeviceCreateStatus::Failed;
    context->m_device = rhi::Device::Create(deviceDesc, &status);
    if (!context->m_device)
    {
        failure = status == rhi::DeviceCreateStatus::Failed ? EditorExitCode::Failure
                                                            : EditorExitCode::Unsupported;
        return nullptr;
    }

    failure = EditorExitCode::Failure;
    rhi::WindowDesc windowDesc;
    windowDesc.title = "Reality Studio";
    windowDesc.visible = false; // Shown with its first frames.
    windowDesc.size = {Side(CVarWidth.Get()), Side(CVarHeight.Get())};
    context->m_window = context->m_windowSystem->OpenWindow(windowDesc);
    if (!context->m_window || !context->RecreateSwapchain())
    {
        return nullptr;
    }
    context->m_frames = std::make_unique<rhi::FramesInFlight>(*context->m_device);
    return context;
}

bool EditorGraphics::RecreateSwapchain()
{
    m_swapchain.reset(); // At most one for each window.
    m_swapchain = rhi::Swapchain::Create(*m_device, *m_window);
    return m_swapchain != nullptr;
}

} // namespace reality::editorapp
