#pragma once

#include <nvrhi/nvrhi.h>

#include <cstdint>
#include <memory>
#include <span>
#include <string>

namespace reality::rhi
{

class Device;

// The top level acceleration structure (TLAS) of a scene, which is what shaders trace against: instances of the
// structures of a BlasPool.
//
// It is always built from scratch, never refitted: positions are relative to the camera, so all of them change when it
// moves; a refitted TLAS traces slower; and the addresses of the BLAS change when they are compacted.
//
// Ownership: whoever owns the scene.
// Lifetime: the Device must outlive it. NVRHI keeps the structure alive while the GPU uses it, but not the BLAS: see
// BlasPool.
// Threads: one at a time, the one that records the frame.
class Tlas
{
public:
    // Requires RayTracingSupport::IsSupported (asserted). nullptr, with the reason logged, if it failed.
    static std::unique_ptr<Tlas> Create(Device& device, std::string debugName);

    Tlas(const Tlas&) = delete;
    Tlas& operator=(const Tlas&) = delete;

    // Makes room for that many instances. When there is not enough it creates a larger structure, so call it before Get.
    // false, with the reason logged, if it could not: it stays as it was, and must not be built with so many.
    bool Reserve(std::uint32_t instanceCount);

    // Never null. For binding sets and RenderGraph::ImportAccelStruct. After a Reserve that has grown it is another one,
    // without contents until Build. NVRHI tracks its state, which is AccelStructRead outside of the command lists.
    nvrhi::rt::IAccelStruct* Get() const noexcept { return m_accelStruct.Get(); }

    // Records the build, which replaces all the contents. It copies instances. They cannot be more than those of Reserve
    // (asserted); none is valid, and no ray hits anything.
    // - transform: the first three rows, from the mesh to the space of the rays. Vulkan requires its 3x3 part to be
    //   invertible: leave out what has a scale of zero.
    // - instanceID: what the shader gets from InstanceID(). 24 bits.
    // - flags: those of nvrhi::rt::InstanceFlags.
    // - blasDeviceAddress: of BlasPool::GetAddress, not 0, after the last Submit.
    //
    // commandList: open, with automatic barriers, so in a RenderGraph the pass has RdgPassFlags::AutomaticBarriers. It
    // waits for all the builds and refits of BLAS before it, and makes them visible to the shaders that trace, which the
    // barriers of NVRHI do not do. It leaves the TLAS in AccelStructWrite: the graph, or NVRHI in the next use, changes it.
    void Build(nvrhi::ICommandList& commandList, std::span<const nvrhi::rt::IndirectInstanceDesc> instances);

private:
    Tlas(Device& device, std::string debugName) noexcept;

    Device& m_device;
    std::string m_debugName;
    nvrhi::rt::AccelStructHandle m_accelStruct;
    nvrhi::BufferHandle m_instances; // Input of the build. Grows with the structure.
    std::uint32_t m_capacity = 0; // Instances.
};

} // namespace reality::rhi
