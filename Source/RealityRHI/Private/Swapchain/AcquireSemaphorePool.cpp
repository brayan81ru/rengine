#include "Swapchain/AcquireSemaphorePool.h"

#include "RhiLogCategories.h"

#include <RealityCore/Log/Log.h>
#include <vulkan/vulkan.hpp>

#include <algorithm>

namespace reality::rhi
{

AcquireSemaphorePool::AcquireSemaphorePool(VkDevice device) noexcept
    : m_device(device)
{
}

AcquireSemaphorePool::~AcquireSemaphorePool()
{
    for (const Entry& entry : m_entries)
    {
        VULKAN_HPP_DEFAULT_DISPATCHER.vkDestroySemaphore(m_device, entry.semaphore, nullptr);
    }
}

VkSemaphore AcquireSemaphorePool::Take(std::uint64_t completedSubmission)
{
    // A free entry has submission 0, which is always completed.
    const auto found = std::find_if(m_entries.begin(), m_entries.end(), [&](const Entry& entry)
                                    { return entry.submission <= completedSubmission; });
    if (found != m_entries.end())
    {
        const VkSemaphore semaphore = found->semaphore;
        m_entries.erase(found);
        return semaphore;
    }

    VkSemaphoreCreateInfo info{};
    info.sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO;
    VkSemaphore semaphore = VK_NULL_HANDLE;
    const VkResult result =
        VULKAN_HPP_DEFAULT_DISPATCHER.vkCreateSemaphore(m_device, &info, nullptr, &semaphore);
    if (result != VK_SUCCESS)
    {
        REALITY_LOG(LogRHI, Error, "vkCreateSemaphore failed: {}",
                    vk::to_string(static_cast<vk::Result>(result)));
        return VK_NULL_HANDLE;
    }
    return semaphore;
}

void AcquireSemaphorePool::Recycle(VkSemaphore semaphore)
{
    m_entries.push_back({semaphore, 0});
}

void AcquireSemaphorePool::Retire(VkSemaphore semaphore, std::uint64_t submission)
{
    m_entries.push_back({semaphore, submission});
}

} // namespace reality::rhi
