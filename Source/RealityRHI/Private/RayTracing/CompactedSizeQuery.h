#pragma once

#include <vulkan/vulkan.hpp>

#include <cstdint>
#include <memory>
#include <span>
#include <vector>

namespace reality::rhi
{

// A query pool with the sizes that some bottom level acceleration structures would have compacted. They must have been
// built allowing compaction.
//
// Lifetime: the GPU must have finished with it before it is destroyed, and the VkDevice must outlive it.
class CompactedSizeQuery
{
public:
    // nullptr, with the reason logged, if it failed. count: not 0.
    static std::unique_ptr<CompactedSizeQuery> Create(vk::Device device, std::uint32_t count);

    ~CompactedSizeQuery();

    CompactedSizeQuery(const CompactedSizeQuery&) = delete;
    CompactedSizeQuery& operator=(const CompactedSizeQuery&) = delete;

    // Records the queries, outside of a render pass, after the builds and AccelStructBarriers. As many as at creation.
    void Record(vk::CommandBuffer commandBuffer, std::span<const vk::AccelerationStructureKHR> accelStructs) const;

    // Once the GPU has finished what Record recorded; it does not wait. Empty, with the reason logged, if it failed.
    std::vector<vk::DeviceSize> Read() const;

private:
    CompactedSizeQuery(vk::Device device, vk::QueryPool pool, std::uint32_t count) noexcept;

    vk::Device m_device;
    vk::QueryPool m_pool;
    std::uint32_t m_count;
};

} // namespace reality::rhi
