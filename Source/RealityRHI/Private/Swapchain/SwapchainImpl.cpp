#include "Swapchain/SwapchainImpl.h"

#include "Device/DeviceImpl.h"
#include "Platform/Glfw/GlfwVulkan.h"
#include "Platform/Glfw/WindowImpl.h"
#include "Platform/Glfw/WindowSystemImpl.h"
#include "RhiLogCategories.h"
#include "Swapchain/SurfaceSupport.h"
#include "Swapchain/SwapchainPlan.h"

#include <RealityCore/Assert/Assert.h>
#include <RealityCore/CVar/CVar.h>
#include <RealityCore/Log/Log.h>

#include <vulkan/vulkan.hpp>

#include <algorithm>
#include <exception>
#include <utility>

namespace reality::rhi
{

namespace
{

core::CVar<std::int32_t> CVarVSync("r.Swapchain.VSync", static_cast<std::int32_t>(VSyncMode::On),
                                   "0: off. 1: on. 2: mailbox.");

core::CVar<std::int32_t> CVarImageCount("r.Swapchain.ImageCount", 3,
                                        "Wanted swapchain images, limited to what the surface allows.");

core::CVar<std::int32_t> CVarAcquireTimeout("r.Swapchain.AcquireTimeout", 250,
                                            "Milliseconds that a frame waits for a swapchain image.");

// Acquisitions in one frame while the images keep being out of date, as during a resize.
constexpr int kAcquireAttempts = 3;

std::string ToText(VkResult result)
{
    return vk::to_string(static_cast<vk::Result>(result));
}

} // namespace

Swapchain::Impl::Impl(Device& owner) noexcept
    : device(owner)
    , m_acquireSemaphores(owner.GetImpl().device)
{
}

Swapchain::Impl::~Impl()
{
    device.WaitIdle();
    swapchain.reset();
    try
    {
        // Releases the textures that the command lists kept alive.
        device.GetNvrhi().runGarbageCollection();
    }
    catch (const std::exception& error)
    {
        REALITY_LOG(LogRHI, Error, "Releasing GPU resources failed: {}", error.what());
    }
    if (surface != VK_NULL_HANDLE)
    {
        VULKAN_HPP_DEFAULT_DISPATCHER.vkDestroySurfaceKHR(device.GetImpl().instance.GetHandle(), surface,
                                                          nullptr);
    }
}

bool Swapchain::Impl::Initialize(Window& window)
{
    Window::Impl& nativeWindow = window.GetImpl();
    nativeWindow.system->AssertOwnerThread();
    if (!device.CanPresent() || nativeWindow.system->platform == WindowPlatform::Headless)
    {
        REALITY_LOG(LogRHI, Error, "The device cannot present to this window");
        return false;
    }

    const auto& api = VULKAN_HPP_DEFAULT_DISPATCHER;
    Device::Impl& impl = device.GetImpl();
    VkResult result =
        GlfwVulkan::CreateSurface(impl.instance.GetHandle(), nativeWindow.handle, surface);
    if (result != VK_SUCCESS)
    {
        REALITY_LOG(LogRHI, Error, "The window surface could not be created: {}", ToText(result));
        return false;
    }

    VkBool32 isSupported = VK_FALSE;
    result = api.vkGetPhysicalDeviceSurfaceSupportKHR(impl.gpu, impl.queues.graphics, surface, &isSupported);
    if (result != VK_SUCCESS || isSupported != VK_TRUE)
    {
        REALITY_LOG(LogRHI, Error, "The graphics queue cannot present to this window");
        return false;
    }

    SurfaceSupport support;
    result = SurfaceSupport::Query(impl.gpu, surface, support);
    if (result != VK_SUCCESS)
    {
        REALITY_LOG(LogRHI, Error, "The window surface could not be queried: {}", ToText(result));
        return false;
    }

    const std::optional<SurfaceFormat> selected = SurfaceFormat::Select(support.formats);
    if (!selected)
    {
        REALITY_LOG(LogRHI, Error, "The window surface has no 8 bit sRGB format");
        return false;
    }
    format = *selected;

    if ((support.capabilities.supportedUsageFlags & SwapchainPlan::kUsage) != SwapchainPlan::kUsage)
    {
        REALITY_LOG(LogRHI, Error, "The window surface images cannot be cleared and drawn to");
        return false;
    }
    return true;
}

SwapchainStatus Swapchain::Impl::BeginFrame(Extent2D framebufferSize)
{
    REALITY_ASSERT_MSG(!hasBackBuffer, "BeginFrame without presenting the previous back buffer");
    if (m_finalStatus != SwapchainStatus::Ready)
    {
        return m_finalStatus;
    }
    if (hasBackBuffer)
    {
        return SwapchainStatus::Ready;
    }
    if (framebufferSize.IsEmpty())
    {
        return SwapchainStatus::Unavailable;
    }

    try
    {
        const SwapchainRequest request = MakeRequest(framebufferSize);
        const auto timeout = static_cast<std::uint64_t>(std::max(CVarAcquireTimeout.Get(), 1)) * 1'000'000u;
        for (int attempt = 0; attempt < kAcquireAttempts; ++attempt)
        {
            if (!swapchain || m_rebuild.NeedsRebuild(request))
            {
                const SwapchainStatus status = Rebuild(request);
                if (status != SwapchainStatus::Ready)
                {
                    return status;
                }
            }

            const VkSemaphore semaphore = m_acquireSemaphores.Take(
                device.GetImpl().vulkanDevice->queueGetCompletedInstance(nvrhi::CommandQueue::Graphics));
            if (semaphore == VK_NULL_HANDLE)
            {
                return Fail("vkCreateSemaphore", VK_ERROR_OUT_OF_HOST_MEMORY);
            }

            const VkResult result = swapchain->Acquire(semaphore, timeout);
            if (result == VK_SUCCESS || result == VK_SUBOPTIMAL_KHR)
            {
                m_acquireSemaphores.Retire(semaphore, swapchain->SubmitAcquireWait(semaphore));
                if (result == VK_SUBOPTIMAL_KHR)
                {
                    // The image is used anyway: it is acquired and its semaphore will be signaled.
                    m_rebuild.OnSuboptimal();
                }
                hasBackBuffer = true;
                backBufferExtent = {swapchain->GetExtent().width, swapchain->GetExtent().height};
                return SwapchainStatus::Ready;
            }

            m_acquireSemaphores.Recycle(semaphore);
            if (result == VK_TIMEOUT || result == VK_NOT_READY)
            {
                return SwapchainStatus::Unavailable;
            }
            if (result != VK_ERROR_OUT_OF_DATE_KHR)
            {
                return Fail("vkAcquireNextImageKHR", result);
            }
            m_rebuild.OnOutOfDate();
        }
        return SwapchainStatus::Unavailable;
    }
    catch (const std::exception& error)
    {
        REALITY_LOG(LogRHI, Error, "{}", error.what());
        return Fail("Beginning a frame", VK_ERROR_UNKNOWN);
    }
}

SwapchainStatus Swapchain::Impl::Present()
{
    REALITY_ASSERT_MSG(hasBackBuffer, "Present without a back buffer");
    if (!hasBackBuffer)
    {
        return m_finalStatus;
    }
    hasBackBuffer = false;

    try
    {
        const VkResult result = swapchain->SubmitPresent();
        switch (result)
        {
        case VK_SUCCESS:
            break;
        case VK_SUBOPTIMAL_KHR:
            m_rebuild.OnSuboptimal();
            break;
        case VK_ERROR_OUT_OF_DATE_KHR:
            m_rebuild.OnOutOfDate();
            break;
        default:
            return Fail("vkQueuePresentKHR", result);
        }
        return SwapchainStatus::Ready;
    }
    catch (const std::exception& error)
    {
        REALITY_LOG(LogRHI, Error, "{}", error.what());
        return Fail("Presenting", VK_ERROR_UNKNOWN);
    }
}

SwapchainRequest Swapchain::Impl::MakeRequest(Extent2D framebufferSize)
{
    SwapchainRequest request;
    request.framebufferSize = framebufferSize;
    request.vsync = static_cast<VSyncMode>(
        std::clamp(CVarVSync.Get(), static_cast<std::int32_t>(VSyncMode::Off),
                   static_cast<std::int32_t>(VSyncMode::Mailbox)));
    request.imageCount = static_cast<std::uint32_t>(std::max(CVarImageCount.Get(), 1));
    return request;
}

SwapchainStatus Swapchain::Impl::Rebuild(const SwapchainRequest& request)
{
    Device::Impl& impl = device.GetImpl();
    SurfaceSupport support;
    VkResult result = SurfaceSupport::Query(impl.gpu, surface, support);
    if (result != VK_SUCCESS)
    {
        return Fail("Querying the surface", result);
    }
    const std::optional<SwapchainPlan> plan = SwapchainPlan::Build(support, request);
    if (!plan)
    {
        return SwapchainStatus::Unavailable;
    }
    if (!device.WaitIdle())
    {
        return Fail("vkDeviceWaitIdle", VK_ERROR_DEVICE_LOST);
    }

    auto next = std::make_unique<VulkanSwapchain>(impl);
    result = next->Create(surface, format, *plan, swapchain.get());
    if (result != VK_SUCCESS)
    {
        // The old one is retired: it is of no use either.
        next.reset();
        swapchain.reset();
        return Fail("Creating the swapchain", result);
    }
    swapchain = std::move(next);
    device.GetNvrhi().runGarbageCollection();
    ++generation;
    m_rebuild.OnRebuilt(request);
    REALITY_LOG(LogRHI, Debug, "Swapchain {}: {}x{}, {} images requested, present mode {}", generation,
                plan->extent.width, plan->extent.height, plan->imageCount,
                vk::to_string(static_cast<vk::PresentModeKHR>(plan->presentMode)));
    return SwapchainStatus::Ready;
}

SwapchainStatus Swapchain::Impl::Fail(const char* operation, VkResult result)
{
    REALITY_LOG(LogRHI, Error, "{} failed: {}", operation, ToText(result));
    m_finalStatus = result == VK_ERROR_SURFACE_LOST_KHR ? SwapchainStatus::SurfaceLost
                                                        : SwapchainStatus::DeviceLost;
    hasBackBuffer = false;
    return m_finalStatus;
}

} // namespace reality::rhi
