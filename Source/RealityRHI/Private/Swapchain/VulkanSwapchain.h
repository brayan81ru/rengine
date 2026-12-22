#pragma once

#include <RealityRHI/Device/Device.h>

#include <nvrhi/nvrhi.h>
#include <vulkan/vulkan.h>

#include <cstdint>
#include <vector>

namespace reality::rhi
{

struct SurfaceFormat;
struct SwapchainPlan;

// A VkSwapchainKHR with its images: one generation of a Swapchain, never modified. It is the only code
// that calls the vk*SwapchainKHR, vkAcquireNextImageKHR and vkQueuePresentKHR functions, because frame
// generation replaces all of them.
//
// Work is submitted through Device::Impl::vulkanDevice: the validation layer of NVRHI ignores
// submissions without command lists. May throw where NVRHI does.
//
// Lifetime: the device and the surface must outlive it. The GPU must be idle when it is destroyed:
// VkSwapchainKHR has no other way of knowing that a presentation ended without
// VK_KHR_swapchain_maintenance1, which is not enabled.
// Threads: the thread of the Swapchain.
class VulkanSwapchain
{
public:
    explicit VulkanSwapchain(Device::Impl& device) noexcept;
    ~VulkanSwapchain();

    VulkanSwapchain(const VulkanSwapchain&) = delete;
    VulkanSwapchain& operator=(const VulkanSwapchain&) = delete;

    // Call it once. Only after VK_SUCCESS may the other functions be used. previous may be null; it is
    // retired even on error, so it can only be destroyed.
    VkResult Create(VkSurfaceKHR surface, const SurfaceFormat& format, const SwapchainPlan& plan,
                    const VulkanSwapchain* previous);

    // vkAcquireNextImageKHR. VK_SUCCESS and VK_SUBOPTIMAL_KHR acquire an image and signal the
    // semaphore; any other result does neither.
    VkResult Acquire(VkSemaphore semaphore, std::uint64_t timeoutNanoseconds);

    // Makes the graphics queue wait for the semaphore given to Acquire, in a submission of its own, so
    // that the wait never stays queued in NVRHI. Returns the number of that submission.
    //
    // The first time an image is acquired, the submission also takes it from the undefined layout to
    // the one of nvrhi::ResourceStates::Present, which NVRHI assumes from then on. NVRHI must not do
    // it: its barrier would start at TOP_OF_PIPE, which does not wait for the semaphore.
    std::uint64_t SubmitAcquireWait(VkSemaphore semaphore);

    // Signals the semaphore of the acquired image after all the work of the graphics queue, and
    // presents the image waiting for it. That semaphore belongs to the image and not to the frame:
    // only acquiring the image again proves that the presentation no longer uses it.
    VkResult SubmitPresent();

    // The acquired image.
    nvrhi::ITexture* GetBackBuffer() const noexcept;

    VkExtent2D GetExtent() const noexcept { return m_extent; }
    VkSwapchainKHR GetHandle() const noexcept { return m_swapchain; }

private:
    struct Image
    {
        nvrhi::TextureHandle texture; // Does not own the VkImage.
        VkSemaphore presentSemaphore = VK_NULL_HANDLE;
        bool wasAcquired = false;
    };

    Device::Impl& m_device;
    VkSwapchainKHR m_swapchain = VK_NULL_HANDLE;
    VkExtent2D m_extent{};
    std::vector<Image> m_images;
    std::uint32_t m_imageIndex = 0;
    nvrhi::CommandListHandle m_layoutCommands; // Created with vulkanDevice.
};

} // namespace reality::rhi
