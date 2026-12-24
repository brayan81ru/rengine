#pragma once

#include <nvrhi/nvrhi.h>
#include <vulkan/vulkan.hpp>

#include <cstdint>
#include <memory>
#include <string>

namespace reality::rhi
{

// A bottom level acceleration structure created with Vulkan in a buffer of NVRHI, to copy into it the compacted form of
// another one: NVRHI cannot create one of a given size.
//
// Lifetime: the GPU must have finished with it before it is destroyed, and the VkDevice must outlive it.
class CompactedAccelStruct
{
public:
    // nullptr, with the reason logged, if there is no memory.
    static std::unique_ptr<CompactedAccelStruct> Create(nvrhi::IDevice& device, vk::Device vulkanDevice,
                                                        std::uint64_t byteSize, const std::string& debugName);

    ~CompactedAccelStruct();

    CompactedAccelStruct(const CompactedAccelStruct&) = delete;
    CompactedAccelStruct& operator=(const CompactedAccelStruct&) = delete;

    vk::AccelerationStructureKHR Get() const noexcept { return m_accelStruct; }

    // Of its memory.
    std::uint64_t GetByteSize() const noexcept { return m_byteSize; }

private:
    CompactedAccelStruct(vk::Device vulkanDevice, nvrhi::BufferHandle buffer,
                         vk::AccelerationStructureKHR accelStruct, std::uint64_t byteSize) noexcept;

    vk::Device m_device;
    nvrhi::BufferHandle m_buffer;
    vk::AccelerationStructureKHR m_accelStruct;
    std::uint64_t m_byteSize;
};

} // namespace reality::rhi
