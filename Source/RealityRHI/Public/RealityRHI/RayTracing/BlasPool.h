#pragma once

#include <RealityRHI/RayTracing/BlasId.h>
#include <RealityRHI/RayTracing/BlasPoolStats.h>

#include <nvrhi/nvrhi.h>

#include <cstdint>
#include <memory>
#include <span>

namespace reality::rhi
{

class Device;
struct BlasDesc;

// The bottom level acceleration structures (BLAS): it builds them, compacts them, refits them, and destroys them when
// the GPU no longer uses them.
//
//   const BlasId id = pool.Add(desc);
//   ... in every frame, before the command list of the frame is executed ...
//   pool.Submit();
//   instance.blasDeviceAddress = pool.GetAddress(id);
//   tlas.Build(commandList, instances);
//
// Compaction: some frames after a build the GPU tells how much memory the structure really needs, and a Submit copies
// it to a smaller one. NVRHI only does it through RTXMU, which the engine does not build: without it,
// compactBottomLevelAccelStructs does nothing. So the pool does it with Vulkan (the query
// ACCELERATION_STRUCTURE_COMPACTED_SIZE and the copy mode COMPACT), and the result is not an nvrhi::rt::IAccelStruct.
// That is why a BLAS is only known by its address, and why Tlas takes addresses.
// Source: Vulkan specification, "Acceleration Structures".
//
// CVar r.RayTracing.BlasCompaction, read by each Add. Defaults to true.
//
// Builds prefer fast tracing: they happen once.
//
// Ownership: whoever owns the geometry.
// Lifetime: the Device must outlive it.
// Threads: always the thread that submits to the Device, see its rules. All the work goes to the graphics queue, and
// what traces must be there too.
class BlasPool
{
public:
    // Requires RayTracingSupport::IsSupported (asserted). nullptr, with the reason logged, if it failed.
    static std::unique_ptr<BlasPool> Create(Device& device);

    // Waits for the GPU. No command list that traces against its structures may be executed afterwards.
    ~BlasPool();

    BlasPool(const BlasPool&) = delete;
    BlasPool& operator=(const BlasPool&) = delete;

    // Creates it, and leaves its build for the next Submit. Until then its buffers must exist, and their contents must be
    // submitted before that Submit; afterwards it does not need them.
    //
    // Invalid, with the reason logged, if the description is not valid or there is no memory.
    BlasId Add(const BlasDesc& desc);

    // Its memory is freed by a later Submit, when the GPU has finished everything submitted before. Invalid does nothing;
    // one that is not there is a programming error (asserted; otherwise ignored).
    void Release(BlasId id);

    // Executes the pending builds and the compactions that are ready, in command lists of its own, and frees what is no
    // longer used. Never waits for the GPU. Call it in every frame, also without changes: otherwise nothing is compacted
    // nor freed. Without work it executes nothing.
    //
    // It changes addresses, so no TLAS built before it may be traced by what is submitted after it: build it again.
    //
    // false, with the reason logged, if it failed: what could not be built has no address, and what could not be compacted
    // stays as it was.
    bool Submit();

    // What goes in IndirectInstanceDesc::blasDeviceAddress, until the next Submit. 0 if it has not been built: leave the
    // instance out.
    std::uint64_t GetAddress(BlasId id) const noexcept;

    // Records the update of an updatable BLAS (asserted), already built, to the vertices that geometries have now. They
    // must be those of its BlasDesc except for the buffers and offsets of the vertices: same triangles, same indices.
    // The address does not change.
    //
    // Tracing gets slower the more the shape differs from the one that was built: release it and add it again when it is
    // too different.
    //
    // commandList: open, with automatic barriers. It waits for what traced against the structure before, but not for
    // other refits, which may overlap. Tlas::Build waits for them: in a RenderGraph, which does not know the BLAS, record
    // both in the same pass.
    void Refit(nvrhi::ICommandList& commandList, BlasId id, std::span<const nvrhi::rt::GeometryDesc> geometries);

    const BlasPoolStats& GetStats() const noexcept;

private:
    struct Impl; // Has the types of Vulkan.

    explicit BlasPool(std::unique_ptr<Impl> impl) noexcept;

    std::unique_ptr<Impl> m_impl;
};

} // namespace reality::rhi
