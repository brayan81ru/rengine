#include <RealityRHI/Resources/HeapSupport.h>

#include "../Device/DeviceImpl.h"

#include <nvrhi/nvrhi.h>
#include <vulkan/vulkan.hpp>

#include <cstdint>

namespace reality::rhi
{

namespace
{

// The memory type that NVRHI gives to a DeviceLocal heap: it asks for every type, and takes the first one
// with the property. See Device::createHeap and VulkanAllocator::allocateMemory.
std::uint32_t GetHeapMemoryTypeBit(vk::PhysicalDevice gpu)
{
    const vk::PhysicalDeviceMemoryProperties memory = gpu.getMemoryProperties();
    for (std::uint32_t i = 0; i < memory.memoryTypeCount; ++i)
    {
        if (memory.memoryTypes[i].propertyFlags & vk::MemoryPropertyFlagBits::eDeviceLocal)
        {
            return 1u << i;
        }
    }
    return 0;
}

// A resource that requires a dedicated allocation cannot be bound to a heap, which MoltenVK may ask for.
template <typename Chain>
bool Accepts(vk::PhysicalDevice gpu, const Chain& requirements)
{
    return !requirements.template get<vk::MemoryDedicatedRequirements>().requiresDedicatedAllocation &&
           (requirements.template get<vk::MemoryRequirements2>().memoryRequirements.memoryTypeBits &
            GetHeapMemoryTypeBit(gpu)) != 0;
}

} // namespace

bool HeapSupport::CanBind(Device& device, nvrhi::ITexture& texture)
{
    const Device::Impl& impl = device.GetImpl();
    const vk::Image image(static_cast<VkImage>(texture.getNativeObject(nvrhi::ObjectTypes::VK_Image).pointer));
    return Accepts(impl.gpu,
                   vk::Device(impl.device)
                       .getImageMemoryRequirements2<vk::MemoryRequirements2, vk::MemoryDedicatedRequirements>(
                           vk::ImageMemoryRequirementsInfo2().setImage(image)));
}

bool HeapSupport::CanBind(Device& device, nvrhi::IBuffer& buffer)
{
    const Device::Impl& impl = device.GetImpl();
    const vk::Buffer handle(
        static_cast<VkBuffer>(buffer.getNativeObject(nvrhi::ObjectTypes::VK_Buffer).pointer));
    return Accepts(impl.gpu,
                   vk::Device(impl.device)
                       .getBufferMemoryRequirements2<vk::MemoryRequirements2, vk::MemoryDedicatedRequirements>(
                           vk::BufferMemoryRequirementsInfo2().setBuffer(handle)));
}

} // namespace reality::rhi
