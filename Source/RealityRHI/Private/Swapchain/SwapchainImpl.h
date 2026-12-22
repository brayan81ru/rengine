#pragma once

#include "Swapchain/AcquireSemaphorePool.h"
#include "Swapchain/SurfaceFormat.h"
#include "Swapchain/SwapchainRebuildTracker.h"
#include "Swapchain/SwapchainRequest.h"
#include "Swapchain/VulkanSwapchain.h"

#include <RealityRHI/Device/Device.h>
#include <RealityRHI/Swapchain/Swapchain.h>

#include <vulkan/vulkan.h>

#include <cstdint>
#include <memory>

namespace reality::rhi
{

// The Vulkan side of a Swapchain: owns the surface and joins the pieces that know how to do each
// thing. BeginFrame and Present turn the exceptions of NVRHI into DeviceLost.
struct Swapchain::Impl
{
    explicit Impl(Device& owner) noexcept;

    // Waits for the GPU and releases the swapchain before the surface. Also correct if Initialize failed
    // at any point.
    ~Impl();

    Impl(const Impl&) = delete;
    Impl& operator=(const Impl&) = delete;

    // Does the work of Swapchain::Create, without creating the swapchain. Call it once. Main thread.
    bool Initialize(Window& window);

    // The functions of Swapchain with the same names.
    SwapchainStatus BeginFrame(Extent2D framebufferSize);
    SwapchainStatus Present();

    Device& device;
    VkSurfaceKHR surface = VK_NULL_HANDLE;
    SurfaceFormat format;
    std::unique_ptr<VulkanSwapchain> swapchain; // Null until there is an area to present to.
    std::uint64_t generation = 0;
    bool hasBackBuffer = false; // Between BeginFrame and Present.
    Extent2D backBufferExtent;  // Of the last Ready; empty before the first one.

private:
    // Reads the CVars.
    static SwapchainRequest MakeRequest(Extent2D framebufferSize);

    // Waits for the GPU and replaces the swapchain. Unavailable, keeping the current one and the
    // rebuild pending, if there is no area to present to. If the creation fails, there is no swapchain.
    SwapchainStatus Rebuild(const SwapchainRequest& request);

    // Logs the error and remembers the final status, SurfaceLost or DeviceLost, that corresponds to it.
    SwapchainStatus Fail(const char* operation, VkResult result);

    AcquireSemaphorePool m_acquireSemaphores;
    SwapchainRebuildTracker m_rebuild;
    SwapchainStatus m_finalStatus = SwapchainStatus::Ready; // Ready: none yet.
};

} // namespace reality::rhi
