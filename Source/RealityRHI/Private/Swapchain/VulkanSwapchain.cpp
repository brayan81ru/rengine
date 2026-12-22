#include "Swapchain/VulkanSwapchain.h"

#include "Device/DeviceImpl.h"
#include "Device/VulkanEnumerate.h"
#include "Swapchain/SurfaceFormat.h"
#include "Swapchain/SwapchainPlan.h"

#include <vulkan/vulkan.hpp>

namespace reality::rhi
{

VulkanSwapchain::VulkanSwapchain(Device::Impl& device) noexcept
    : m_device(device)
{
}

VulkanSwapchain::~VulkanSwapchain()
{
    const auto& api = VULKAN_HPP_DEFAULT_DISPATCHER;
    // The views of the images go before the images do.
    for (Image& image : m_images)
    {
        image.texture = nullptr;
    }
    if (m_swapchain != VK_NULL_HANDLE)
    {
        api.vkDestroySwapchainKHR(m_device.device, m_swapchain, nullptr);
    }
    // After the swapchain: the presentations that waited for them are gone with it.
    for (const Image& image : m_images)
    {
        if (image.presentSemaphore != VK_NULL_HANDLE)
        {
            api.vkDestroySemaphore(m_device.device, image.presentSemaphore, nullptr);
        }
    }
}

VkResult VulkanSwapchain::Create(VkSurfaceKHR surface, const SurfaceFormat& format,
                                 const SwapchainPlan& plan, const VulkanSwapchain* previous)
{
    const auto& api = VULKAN_HPP_DEFAULT_DISPATCHER;

    VkSwapchainCreateInfoKHR info{};
    info.sType = VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR;
    info.surface = surface;
    info.minImageCount = plan.imageCount;
    info.imageFormat = format.vulkan.format;
    info.imageColorSpace = format.vulkan.colorSpace;
    info.imageExtent = plan.extent;
    info.imageArrayLayers = 1;
    info.imageUsage = SwapchainPlan::kUsage;
    // The graphics queue draws and presents.
    info.imageSharingMode = VK_SHARING_MODE_EXCLUSIVE;
    info.preTransform = plan.preTransform;
    info.compositeAlpha = plan.compositeAlpha;
    info.presentMode = plan.presentMode;
    info.clipped = VK_TRUE;
    info.oldSwapchain = previous != nullptr ? previous->m_swapchain : VK_NULL_HANDLE;

    VkResult result = api.vkCreateSwapchainKHR(m_device.device, &info, nullptr, &m_swapchain);
    if (result != VK_SUCCESS)
    {
        m_swapchain = VK_NULL_HANDLE;
        return result;
    }
    m_extent = plan.extent;

    const std::vector<VkImage> images = VulkanEnumerate<VkImage>(
        [&](std::uint32_t* count, VkImage* values)
        { return api.vkGetSwapchainImagesKHR(m_device.device, m_swapchain, count, values); });
    if (images.empty())
    {
        return VK_ERROR_INITIALIZATION_FAILED;
    }

    nvrhi::TextureDesc desc;
    desc.width = plan.extent.width;
    desc.height = plan.extent.height;
    desc.format = format.format;
    desc.debugName = "Back buffer";
    desc.isShaderResource = false;
    desc.isRenderTarget = true;
    desc.enableAutomaticStateTracking(nvrhi::ResourceStates::Present);

    VkSemaphoreCreateInfo semaphoreInfo{};
    semaphoreInfo.sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO;

    m_images.resize(images.size());
    for (std::size_t index = 0; index < images.size(); ++index)
    {
        Image& image = m_images[index];
        image.texture = m_device.vulkanDevice->createHandleForNativeTexture(
            nvrhi::ObjectTypes::VK_Image, nvrhi::Object(images[index]), desc);
        if (!image.texture)
        {
            return VK_ERROR_INITIALIZATION_FAILED;
        }
        result = api.vkCreateSemaphore(m_device.device, &semaphoreInfo, nullptr, &image.presentSemaphore);
        if (result != VK_SUCCESS)
        {
            image.presentSemaphore = VK_NULL_HANDLE;
            return result;
        }
    }

    m_layoutCommands = m_device.vulkanDevice->createCommandList();
    return m_layoutCommands ? VK_SUCCESS : VK_ERROR_INITIALIZATION_FAILED;
}

VkResult VulkanSwapchain::Acquire(VkSemaphore semaphore, std::uint64_t timeoutNanoseconds)
{
    return VULKAN_HPP_DEFAULT_DISPATCHER.vkAcquireNextImageKHR(
        m_device.device, m_swapchain, timeoutNanoseconds, semaphore, VK_NULL_HANDLE, &m_imageIndex);
}

std::uint64_t VulkanSwapchain::SubmitAcquireWait(VkSemaphore semaphore)
{
    nvrhi::vulkan::IDevice& device = *m_device.vulkanDevice;
    // Binary semaphore: the value is ignored. NVRHI waits at TOP_OF_PIPE, which as a destination means
    // all the commands that follow.
    device.queueWaitForSemaphore(nvrhi::CommandQueue::Graphics, semaphore, 0);

    Image& image = m_images[m_imageIndex];
    if (image.wasAcquired)
    {
        return device.executeCommandLists(nullptr, 0, nvrhi::CommandQueue::Graphics);
    }

    m_layoutCommands->open();
    VkImageMemoryBarrier2 barrier{};
    barrier.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER_2;
    // ALL_COMMANDS chains with the wait for the semaphore.
    barrier.srcStageMask = VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT;
    barrier.srcAccessMask = VK_ACCESS_2_NONE;
    barrier.dstStageMask = VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT;
    barrier.dstAccessMask = VK_ACCESS_2_MEMORY_READ_BIT;
    barrier.oldLayout = VK_IMAGE_LAYOUT_UNDEFINED;
    barrier.newLayout = VK_IMAGE_LAYOUT_PRESENT_SRC_KHR;
    barrier.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    barrier.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    barrier.image = image.texture->getNativeObject(nvrhi::ObjectTypes::VK_Image);
    barrier.subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1};

    VkDependencyInfo dependency{};
    dependency.sType = VK_STRUCTURE_TYPE_DEPENDENCY_INFO;
    dependency.imageMemoryBarrierCount = 1;
    dependency.pImageMemoryBarriers = &barrier;
    const VkCommandBuffer commands =
        m_layoutCommands->getNativeObject(nvrhi::ObjectTypes::VK_CommandBuffer);
    VULKAN_HPP_DEFAULT_DISPATCHER.vkCmdPipelineBarrier2(commands, &dependency);

    m_layoutCommands->beginTrackingTextureState(image.texture, nvrhi::AllSubresources,
                                                nvrhi::ResourceStates::Present);
    m_layoutCommands->close();
    image.wasAcquired = true;
    return device.executeCommandList(m_layoutCommands, nvrhi::CommandQueue::Graphics);
}

VkResult VulkanSwapchain::SubmitPresent()
{
    const auto& api = VULKAN_HPP_DEFAULT_DISPATCHER;
    nvrhi::vulkan::IDevice& device = *m_device.vulkanDevice;
    const Image& image = m_images[m_imageIndex];

    device.queueSignalSemaphore(nvrhi::CommandQueue::Graphics, image.presentSemaphore, 0);
    device.executeCommandLists(nullptr, 0, nvrhi::CommandQueue::Graphics);

    VkQueue queue = VK_NULL_HANDLE;
    api.vkGetDeviceQueue(m_device.device, m_device.queues.graphics, 0, &queue);

    VkPresentInfoKHR info{};
    info.sType = VK_STRUCTURE_TYPE_PRESENT_INFO_KHR;
    info.waitSemaphoreCount = 1;
    info.pWaitSemaphores = &image.presentSemaphore;
    info.swapchainCount = 1;
    info.pSwapchains = &m_swapchain;
    info.pImageIndices = &m_imageIndex;
    return api.vkQueuePresentKHR(queue, &info);
}

nvrhi::ITexture* VulkanSwapchain::GetBackBuffer() const noexcept
{
    return m_images[m_imageIndex].texture;
}

} // namespace reality::rhi
