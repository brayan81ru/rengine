#include "CompactedAccelStruct.h"

#include "../RhiLogCategories.h"

#include <RealityCore/Log/Log.h>

#include <exception>
#include <utility>

namespace reality::rhi
{

std::unique_ptr<CompactedAccelStruct> CompactedAccelStruct::Create(nvrhi::IDevice& device, vk::Device vulkanDevice,
                                                                   std::uint64_t byteSize,
                                                                   const std::string& debugName)
{
    try
    {
        nvrhi::BufferDesc desc;
        desc.byteSize = byteSize;
        desc.isAccelStructStorage = true;
        desc.debugName = debugName;
        nvrhi::BufferHandle buffer = device.createBuffer(desc);
        if (!buffer)
        {
            REALITY_LOG(LogRHI, Error, "BLAS '{}': no memory for {} bytes", debugName, byteSize);
            return nullptr;
        }
        const std::uint64_t memory = device.getBufferMemoryRequirements(buffer).size;
        const vk::Buffer native(
            static_cast<VkBuffer>(buffer->getNativeObject(nvrhi::ObjectTypes::VK_Buffer).pointer));
        const vk::AccelerationStructureKHR accelStruct = vulkanDevice.createAccelerationStructureKHR(
            vk::AccelerationStructureCreateInfoKHR()
                .setType(vk::AccelerationStructureTypeKHR::eBottomLevel)
                .setBuffer(native)
                .setSize(byteSize));
        return std::unique_ptr<CompactedAccelStruct>(
            new CompactedAccelStruct(vulkanDevice, std::move(buffer), accelStruct, memory));
    }
    catch (const std::exception& error)
    {
        REALITY_LOG(LogRHI, Error, "BLAS '{}': creating the compacted structure failed: {}", debugName, error.what());
        return nullptr;
    }
}

CompactedAccelStruct::CompactedAccelStruct(vk::Device vulkanDevice, nvrhi::BufferHandle buffer,
                                           vk::AccelerationStructureKHR accelStruct,
                                           std::uint64_t byteSize) noexcept
    : m_device(vulkanDevice)
    , m_buffer(std::move(buffer))
    , m_accelStruct(accelStruct)
    , m_byteSize(byteSize)
{
}

CompactedAccelStruct::~CompactedAccelStruct()
{
    // Before its buffer, which goes with the members.
    m_device.destroyAccelerationStructureKHR(m_accelStruct);
}

} // namespace reality::rhi
