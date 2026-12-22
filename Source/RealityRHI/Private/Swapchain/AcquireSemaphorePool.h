#pragma once

#include <vulkan/vulkan.h>

#include <cstdint>
#include <vector>

namespace reality::rhi
{

// Binary semaphores for vkAcquireNextImageKHR. The image is not known before acquiring, so they cannot
// belong to the images. Each one is reused once the graphics submission that waited for it finishes,
// which makes the pool independent of FramesInFlight; it grows to as many as that requires.
//
// Submissions are numbered by NVRHI: what executeCommandLists returns and queueGetCompletedInstance
// reaches.
//
// Lifetime: the VkDevice must outlive it. The GPU must be idle when it is destroyed.
// Threads: the thread of the Swapchain.
class AcquireSemaphorePool
{
public:
    explicit AcquireSemaphorePool(VkDevice device) noexcept;
    ~AcquireSemaphorePool();

    AcquireSemaphorePool(const AcquireSemaphorePool&) = delete;
    AcquireSemaphorePool& operator=(const AcquireSemaphorePool&) = delete;

    // An unsignaled semaphore without pending operations, created if none is free. It must be given
    // back with Recycle or Retire. VK_NULL_HANDLE, with the reason logged, if it cannot be created.
    VkSemaphore Take(std::uint64_t completedSubmission);

    // Gives back a semaphore that was not used: the acquisition returned neither VK_SUCCESS nor
    // VK_SUBOPTIMAL_KHR.
    void Recycle(VkSemaphore semaphore);

    // Gives back a semaphore for which that submission waits.
    void Retire(VkSemaphore semaphore, std::uint64_t submission);

private:
    struct Entry
    {
        VkSemaphore semaphore = VK_NULL_HANDLE;
        std::uint64_t submission = 0; // 0: free.
    };

    VkDevice m_device;
    std::vector<Entry> m_entries; // The ones given back.
};

} // namespace reality::rhi
