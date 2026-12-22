#pragma once

namespace nvrhi
{
class IBuffer;
class ITexture;
}

namespace reality::rhi
{

class Device;

// Whether a virtual resource can be bound to a heap made with IDevice::createHeap and
// HeapType::DeviceLocal. NVRHI on Vulkan allocates those heaps from the first device local memory type,
// without knowing what they will hold, and its MemoryRequirements omit the types that a resource accepts.
// Binding to another type is invalid, so ask before binding; without support, create the resource with its
// own memory.
//
// Threads: any.
class HeapSupport
{
public:
    // The resource must have been created with isVirtual.
    static bool CanBind(Device& device, nvrhi::ITexture& texture);
    static bool CanBind(Device& device, nvrhi::IBuffer& buffer);
};

} // namespace reality::rhi
