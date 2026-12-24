#include "CompactedSizeQuery.h"

#include "../RhiLogCategories.h"

#include <RealityCore/Log/Log.h>

#include <exception>

namespace reality::rhi
{

namespace
{

constexpr auto kType = vk::QueryType::eAccelerationStructureCompactedSizeKHR;

} // namespace

std::unique_ptr<CompactedSizeQuery> CompactedSizeQuery::Create(vk::Device device, std::uint32_t count)
{
    try
    {
        const vk::QueryPool pool =
            device.createQueryPool(vk::QueryPoolCreateInfo().setQueryType(kType).setQueryCount(count));
        return std::unique_ptr<CompactedSizeQuery>(new CompactedSizeQuery(device, pool, count));
    }
    catch (const std::exception& error)
    {
        REALITY_LOG(LogRHI, Error, "BLAS: creating {} compaction queries failed: {}", count, error.what());
        return nullptr;
    }
}

CompactedSizeQuery::CompactedSizeQuery(vk::Device device, vk::QueryPool pool, std::uint32_t count) noexcept
    : m_device(device)
    , m_pool(pool)
    , m_count(count)
{
}

CompactedSizeQuery::~CompactedSizeQuery()
{
    m_device.destroyQueryPool(m_pool);
}

void CompactedSizeQuery::Record(vk::CommandBuffer commandBuffer,
                                std::span<const vk::AccelerationStructureKHR> accelStructs) const
{
    commandBuffer.resetQueryPool(m_pool, 0, m_count);
    commandBuffer.writeAccelerationStructuresPropertiesKHR(static_cast<std::uint32_t>(accelStructs.size()),
                                                           accelStructs.data(), kType, m_pool, 0);
}

std::vector<vk::DeviceSize> CompactedSizeQuery::Read() const
{
    std::vector<vk::DeviceSize> sizes(m_count, 0);
    // The C function: the one of vulkan.hpp throws on some results and not on others.
    const VkResult result = VULKAN_HPP_DEFAULT_DISPATCHER.vkGetQueryPoolResults(
        m_device, m_pool, 0, m_count, sizes.size() * sizeof(vk::DeviceSize), sizes.data(), sizeof(vk::DeviceSize),
        VK_QUERY_RESULT_64_BIT);
    if (result != VK_SUCCESS)
    {
        REALITY_LOG(LogRHI, Error, "BLAS: reading the compacted sizes failed with result {}",
                    static_cast<int>(result));
        sizes.clear();
    }
    return sizes;
}

} // namespace reality::rhi
