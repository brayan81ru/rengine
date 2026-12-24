#include <RealityRHI/RayTracing/BlasPool.h>

#include "../Device/DeviceImpl.h"
#include "../RhiLogCategories.h"
#include "AccelStructBarriers.h"
#include "CompactedAccelStruct.h"
#include "CompactedSizeQuery.h"

#include <RealityCore/Assert/Assert.h>
#include <RealityCore/CVar/CVar.h>
#include <RealityCore/Log/Log.h>
#include <RealityRHI/Device/Device.h>
#include <RealityRHI/RayTracing/BlasDesc.h>
#include <RealityRHI/RayTracing/RayTracingSupport.h>

#include <vulkan/vulkan.hpp>

#include <algorithm>
#include <cstddef>
#include <deque>
#include <exception>
#include <iterator>
#include <string>
#include <utility>
#include <vector>

namespace reality::rhi
{

namespace
{

core::CVar<bool> CVarCompaction("r.RayTracing.BlasCompaction", true,
                                "Copies each static BLAS to a smaller one once the GPU has told its real size.");

// NVRHI gives each chunk of scratch memory its own allocation: large ones, to have few.
constexpr std::size_t kScratchChunkSize = 4 * 1024 * 1024;

using BuildFlags = nvrhi::rt::AccelStructBuildFlags;

const BuildFlags kUpdatableFlags = BuildFlags::PreferFastTrace | BuildFlags::AllowUpdate;

// The reason why a geometry cannot be built, or null.
const char* FindError(const nvrhi::rt::GeometryDesc& geometry) noexcept
{
    if (geometry.geometryType != nvrhi::rt::GeometryType::Triangles)
    {
        return "not triangles";
    }
    const nvrhi::rt::GeometryTriangles& triangles = geometry.geometryData.triangles;
    if (triangles.vertexBuffer == nullptr || triangles.vertexCount == 0 ||
        triangles.vertexFormat == nvrhi::Format::UNKNOWN || triangles.vertexStride == 0)
    {
        return "no vertices";
    }
    const bool isIndexed = triangles.indexFormat != nvrhi::Format::UNKNOWN;
    if (isIndexed != (triangles.indexBuffer != nullptr) ||
        (isIndexed && triangles.indexFormat != nvrhi::Format::R16_UINT &&
         triangles.indexFormat != nvrhi::Format::R32_UINT))
    {
        return "indices need a buffer and 16 or 32 bits";
    }
    const std::uint32_t corners = isIndexed ? triangles.indexCount : triangles.vertexCount;
    if (corners == 0 || corners % 3 != 0)
    {
        return "not a whole number of triangles";
    }
    for (const nvrhi::IBuffer* buffer : {triangles.vertexBuffer, triangles.indexBuffer})
    {
        if (buffer != nullptr &&
            (!buffer->getDesc().isAccelStructBuildInput || !buffer->getDesc().keepInitialState))
        {
            return "a buffer without isAccelStructBuildInput or without automatic state tracking";
        }
    }
    return nullptr;
}

// What an update cannot change.
bool IsSameShape(const nvrhi::rt::GeometryDesc& a, const nvrhi::rt::GeometryDesc& b) noexcept
{
    const nvrhi::rt::GeometryTriangles& x = a.geometryData.triangles;
    const nvrhi::rt::GeometryTriangles& y = b.geometryData.triangles;
    return b.geometryType == a.geometryType && a.flags == b.flags && a.useTransform == b.useTransform &&
           x.indexFormat == y.indexFormat && x.vertexFormat == y.vertexFormat && x.indexCount == y.indexCount &&
           x.vertexCount == y.vertexCount;
}

// The buffers of some geometries, to keep them alive while the GPU reads them.
void Hold(std::span<const nvrhi::rt::GeometryDesc> geometries, std::vector<nvrhi::BufferHandle>& buffers)
{
    for (const nvrhi::rt::GeometryDesc& geometry : geometries)
    {
        const nvrhi::rt::GeometryTriangles& triangles = geometry.geometryData.triangles;
        for (nvrhi::IBuffer* buffer : {triangles.vertexBuffer, triangles.indexBuffer})
        {
            if (buffer != nullptr)
            {
                buffers.emplace_back(buffer);
            }
        }
    }
}

struct Slot
{
    // The one of NVRHI, until it is compacted.
    nvrhi::rt::AccelStructHandle built;
    std::unique_ptr<CompactedAccelStruct> compacted;
    // The geometries of the description: what the build, and then Refit, need.
    std::vector<nvrhi::rt::GeometryDesc> geometries;
    std::vector<nvrhi::BufferHandle> inputs; // Until the build is submitted.
    std::string debugName;
    std::uint64_t address = 0;
    std::uint64_t byteSize = 0;
    std::uint64_t uncompactedByteSize = 0;
    std::uint32_t generation = 0; // Changes on Release.
    bool isUsed = false;
    bool isUpdatable = false;
    bool allowsCompaction = false;
    bool isAwaitingCompaction = false;
};

// A slot, if it has not been released since.
struct SlotRef
{
    std::uint32_t index;
    std::uint32_t generation;
};

// What one Submit leaves for when the GPU has finished it: destroying the members frees it.
struct Submission
{
    nvrhi::EventQueryHandle finished;
    std::vector<nvrhi::rt::AccelStructHandle> accelStructs;
    std::vector<std::unique_ptr<CompactedAccelStruct>> compacted;
    std::vector<nvrhi::BufferHandle> buffers;
    std::unique_ptr<CompactedSizeQuery> sizes; // Of toCompact, in its order.
    std::vector<SlotRef> toCompact;
};

// A compaction that is ready to be recorded.
struct Copy
{
    std::uint32_t slot;
    std::unique_ptr<CompactedAccelStruct> destination;
};

vk::AccelerationStructureKHR NativeOf(nvrhi::rt::IAccelStruct& accelStruct)
{
    return vk::AccelerationStructureKHR(static_cast<VkAccelerationStructureKHR>(
        accelStruct.getNativeObject(nvrhi::ObjectTypes::VK_AccelerationStructureKHR).pointer));
}

} // namespace

struct BlasPool::Impl
{
    explicit Impl(Device& usedDevice)
        : device(usedDevice)
        , vulkanDevice(usedDevice.GetImpl().device)
    {
    }

    Device& device;
    vk::Device vulkanDevice;
    std::vector<Slot> slots;
    std::vector<std::uint32_t> freeSlots;
    std::vector<SlotRef> pendingBuilds;
    Submission released; // Waiting for the next Submit, which tells when the GPU no longer uses it.
    std::deque<Submission> submissions; // The oldest first.
    BlasPoolStats stats;

    Slot* Find(BlasId id) noexcept;
    Slot* Find(const SlotRef& ref) noexcept;
    // NVRHI would return the address of the buffer instead of the one of the structure.
    std::uint64_t GetDeviceAddress(vk::AccelerationStructureKHR accelStruct) const;
    void CollectFinished(std::vector<Copy>& copies);
    void PrepareCompactions(const Submission& finished, std::vector<Copy>& copies);
    void RecordCopies(vk::CommandBuffer commandBuffer, std::vector<Copy>& copies, Submission& submission);
    void RecordBuilds(nvrhi::ICommandList& commandList, Submission& submission);
    bool Execute(std::vector<Copy>& copies, Submission& submission);
    void ForgetPendingBuilds() noexcept;
    void UpdateStats() noexcept;
};

Slot* BlasPool::Impl::Find(BlasId id) noexcept
{
    const auto index = static_cast<std::uint32_t>(id);
    return index < slots.size() && slots[index].isUsed ? &slots[index] : nullptr;
}

Slot* BlasPool::Impl::Find(const SlotRef& ref) noexcept
{
    Slot& slot = slots[ref.index];
    return slot.isUsed && slot.generation == ref.generation ? &slot : nullptr;
}

std::uint64_t BlasPool::Impl::GetDeviceAddress(vk::AccelerationStructureKHR accelStruct) const
{
    return vulkanDevice.getAccelerationStructureAddressKHR(
        vk::AccelerationStructureDeviceAddressInfoKHR().setAccelerationStructure(accelStruct));
}

void BlasPool::Impl::CollectFinished(std::vector<Copy>& copies)
{
    nvrhi::IDevice& nvrhiDevice = device.GetNvrhi();
    while (!submissions.empty() && nvrhiDevice.pollEventQuery(submissions.front().finished))
    {
        PrepareCompactions(submissions.front(), copies);
        submissions.pop_front();
    }
}

void BlasPool::Impl::PrepareCompactions(const Submission& finished, std::vector<Copy>& copies)
{
    if (!finished.sizes)
    {
        return;
    }
    const std::vector<vk::DeviceSize> sizes = finished.sizes->Read();
    for (std::size_t i = 0; i < finished.toCompact.size(); ++i)
    {
        Slot* const slot = Find(finished.toCompact[i]);
        if (slot == nullptr)
        {
            continue;
        }
        slot->isAwaitingCompaction = false;
        if (sizes.empty() || sizes[i] == 0)
        {
            continue; // It stays as it was.
        }
        std::unique_ptr<CompactedAccelStruct> destination = CompactedAccelStruct::Create(
            device.GetNvrhi(), vulkanDevice, sizes[i], slot->debugName);
        // Not worth it if the memory does not shrink, as happens with very small meshes.
        if (destination && destination->GetByteSize() < slot->byteSize)
        {
            copies.push_back({finished.toCompact[i].index, std::move(destination)});
        }
    }
}

void BlasPool::Impl::RecordCopies(vk::CommandBuffer commandBuffer, std::vector<Copy>& copies,
                                  Submission& submission)
{
    for (Copy& copy : copies)
    {
        Slot& slot = slots[copy.slot];
        commandBuffer.copyAccelerationStructureKHR(vk::CopyAccelerationStructureInfoKHR()
                                                       .setSrc(NativeOf(*slot.built))
                                                       .setDst(copy.destination->Get())
                                                       .setMode(vk::CopyAccelerationStructureModeKHR::eCompact));
        slot.address = GetDeviceAddress(copy.destination->Get());
        slot.byteSize = copy.destination->GetByteSize();
        slot.compacted = std::move(copy.destination);
        // Also read by what was submitted before, so it goes when this has finished.
        submission.accelStructs.push_back(std::move(slot.built));
        slot.built = nullptr;
    }
}

void BlasPool::Impl::RecordBuilds(nvrhi::ICommandList& commandList, Submission& submission)
{
    std::vector<vk::AccelerationStructureKHR> compactable;
    for (const SlotRef& ref : pendingBuilds)
    {
        Slot* const slot = Find(ref);
        if (slot == nullptr)
        {
            continue;
        }
        // With the flags of its creation, which give the size of the structure.
        commandList.buildBottomLevelAccelStruct(slot->built, slot->geometries.data(), slot->geometries.size(),
                                                slot->built->getDesc().buildFlags);
        slot->address = GetDeviceAddress(NativeOf(*slot->built));
        std::move(slot->inputs.begin(), slot->inputs.end(), std::back_inserter(submission.buffers));
        slot->inputs.clear();
        if (slot->allowsCompaction)
        {
            compactable.push_back(NativeOf(*slot->built));
            submission.toCompact.push_back(ref);
        }
    }
    if (compactable.empty())
    {
        return;
    }
    submission.sizes = CompactedSizeQuery::Create(vulkanDevice, static_cast<std::uint32_t>(compactable.size()));
    if (!submission.sizes)
    {
        submission.toCompact.clear();
        return;
    }
    AccelStructBarriers::BeforeCompactedSizeQueries(commandList);
    const vk::CommandBuffer commandBuffer(static_cast<VkCommandBuffer>(
        commandList.getNativeObject(nvrhi::ObjectTypes::VK_CommandBuffer).pointer));
    submission.sizes->Record(commandBuffer, compactable);
    for (const SlotRef& ref : submission.toCompact)
    {
        slots[ref.index].isAwaitingCompaction = true;
    }
}

bool BlasPool::Impl::Execute(std::vector<Copy>& copies, Submission& submission)
{
    try
    {
        nvrhi::IDevice& nvrhiDevice = device.GetNvrhi();
        // Its own list, which is released at once: its scratch memory, without limit, lives until the GPU finishes.
        const nvrhi::CommandListHandle commandList = nvrhiDevice.createCommandList(
            nvrhi::CommandListParameters().setScratchChunkSize(kScratchChunkSize).setScratchMaxMemory(0));
        if (!commandList)
        {
            REALITY_LOG(LogRHI, Error, "BLAS: creating a command list failed");
            return false;
        }
        commandList->open();
        AccelStructBarriers::BeforeBottomLevelBuilds(*commandList);
        const vk::CommandBuffer commandBuffer(static_cast<VkCommandBuffer>(
            commandList->getNativeObject(nvrhi::ObjectTypes::VK_CommandBuffer).pointer));
        RecordCopies(commandBuffer, copies, submission);
        RecordBuilds(*commandList, submission);
        commandList->close();
        nvrhiDevice.executeCommandList(commandList);
    }
    catch (const std::exception& error)
    {
        REALITY_LOG(LogRHI, Error, "BLAS: building or compacting failed: {}", error.what());
        return false;
    }
    return true;
}

void BlasPool::Impl::ForgetPendingBuilds() noexcept
{
    for (const SlotRef& ref : pendingBuilds)
    {
        if (Slot* const slot = Find(ref))
        {
            slot->address = 0;
            slot->isAwaitingCompaction = false;
        }
    }
}

void BlasPool::Impl::UpdateStats() noexcept
{
    stats = {};
    for (const Slot& slot : slots)
    {
        if (!slot.isUsed || slot.address == 0)
        {
            continue;
        }
        ++stats.count;
        stats.compactedCount += slot.compacted ? 1u : 0u;
        stats.pendingCompactionCount += slot.isAwaitingCompaction ? 1u : 0u;
        stats.byteSize += slot.byteSize;
        stats.uncompactedByteSize += slot.uncompactedByteSize;
    }
}

std::unique_ptr<BlasPool> BlasPool::Create(Device& device)
{
    REALITY_ASSERT(RayTracingSupport::IsSupported(device.GetCaps()));
    if (!RayTracingSupport::IsSupported(device.GetCaps()))
    {
        return nullptr;
    }
    return std::unique_ptr<BlasPool>(new BlasPool(std::make_unique<Impl>(device)));
}

BlasPool::BlasPool(std::unique_ptr<Impl> impl) noexcept
    : m_impl(std::move(impl))
{
}

BlasPool::~BlasPool()
{
    // Also if it fails: the device is lost then, and nothing runs on it.
    m_impl->device.WaitIdle();
}

BlasId BlasPool::Add(const BlasDesc& desc)
{
    if (desc.geometries.empty())
    {
        REALITY_LOG(LogRHI, Error, "BLAS '{}': no geometries", desc.debugName);
        return BlasId::Invalid;
    }
    for (std::size_t i = 0; i < desc.geometries.size(); ++i)
    {
        if (const char* const error = FindError(desc.geometries[i]))
        {
            REALITY_LOG(LogRHI, Error, "BLAS '{}', geometry {}: {}", desc.debugName, i, error);
            return BlasId::Invalid;
        }
    }

    Slot slot;
    slot.geometries.assign(desc.geometries.begin(), desc.geometries.end());
    slot.debugName = desc.debugName;
    slot.isUpdatable = desc.isUpdatable;
    slot.allowsCompaction = !desc.isUpdatable && CVarCompaction.Get();
    try
    {
        nvrhi::rt::AccelStructDesc accelStructDesc;
        accelStructDesc.bottomLevelGeometries = slot.geometries;
        accelStructDesc.debugName = desc.debugName;
        accelStructDesc.buildFlags =
            desc.isUpdatable ? kUpdatableFlags
            : slot.allowsCompaction ? BuildFlags::PreferFastTrace | BuildFlags::AllowCompaction
                                    : BuildFlags::PreferFastTrace;
        nvrhi::IDevice& device = m_impl->device.GetNvrhi();
        slot.built = device.createAccelStruct(accelStructDesc);
        if (!slot.built)
        {
            REALITY_LOG(LogRHI, Error, "BLAS '{}': no memory", desc.debugName);
            return BlasId::Invalid;
        }
        slot.byteSize = device.getAccelStructMemoryRequirements(slot.built).size;
        slot.uncompactedByteSize = slot.byteSize;
    }
    catch (const std::exception& error)
    {
        REALITY_LOG(LogRHI, Error, "BLAS '{}': creating it failed: {}", desc.debugName, error.what());
        return BlasId::Invalid;
    }
    Hold(desc.geometries, slot.inputs);
    slot.isUsed = true;

    std::uint32_t index = 0;
    if (m_impl->freeSlots.empty())
    {
        index = static_cast<std::uint32_t>(m_impl->slots.size());
        m_impl->slots.emplace_back();
    }
    else
    {
        index = m_impl->freeSlots.back();
        m_impl->freeSlots.pop_back();
    }
    slot.generation = m_impl->slots[index].generation;
    m_impl->pendingBuilds.push_back({index, slot.generation});
    m_impl->slots[index] = std::move(slot);
    return static_cast<BlasId>(index);
}

void BlasPool::Release(BlasId id)
{
    if (id == BlasId::Invalid)
    {
        return;
    }
    Slot* const slot = m_impl->Find(id);
    REALITY_ASSERT(slot != nullptr);
    if (slot == nullptr)
    {
        return;
    }
    // One that was never built is not used by the GPU.
    if (slot->address != 0)
    {
        if (slot->built)
        {
            m_impl->released.accelStructs.push_back(std::move(slot->built));
        }
        if (slot->compacted)
        {
            m_impl->released.compacted.push_back(std::move(slot->compacted));
        }
    }
    const std::uint32_t generation = slot->generation + 1;
    *slot = Slot{};
    slot->generation = generation;
    m_impl->freeSlots.push_back(static_cast<std::uint32_t>(id));
    m_impl->UpdateStats();
}

bool BlasPool::Submit()
{
    std::vector<Copy> copies;
    m_impl->CollectFinished(copies);

    Submission submission = std::exchange(m_impl->released, Submission{});
    bool isDone = true;
    if (!copies.empty() || !m_impl->pendingBuilds.empty())
    {
        isDone = m_impl->Execute(copies, submission);
        if (!isDone)
        {
            m_impl->ForgetPendingBuilds();
            submission.sizes.reset();
            submission.toCompact.clear();
        }
        m_impl->pendingBuilds.clear();
    }
    if (!submission.accelStructs.empty() || !submission.compacted.empty() || !submission.buffers.empty() ||
        submission.sizes)
    {
        nvrhi::IDevice& device = m_impl->device.GetNvrhi();
        submission.finished = device.createEventQuery();
        // Signaled by what has been submitted to the queue up to now, also before this call.
        device.setEventQuery(submission.finished, nvrhi::CommandQueue::Graphics);
        m_impl->submissions.push_back(std::move(submission));
    }
    m_impl->UpdateStats();
    return isDone;
}

std::uint64_t BlasPool::GetAddress(BlasId id) const noexcept
{
    const Slot* const slot = m_impl->Find(id);
    return slot != nullptr ? slot->address : 0;
}

void BlasPool::Refit(nvrhi::ICommandList& commandList, BlasId id,
                     std::span<const nvrhi::rt::GeometryDesc> geometries)
{
    const Slot* const slot = m_impl->Find(id);
    const bool isValid = slot != nullptr && slot->isUpdatable && slot->address != 0 &&
                         std::equal(geometries.begin(), geometries.end(), slot->geometries.begin(),
                                    slot->geometries.end(), [](const auto& a, const auto& b) {
                                        return IsSameShape(a, b) && FindError(a) == nullptr;
                                    });
    REALITY_ASSERT(isValid);
    if (!isValid)
    {
        return;
    }
    AccelStructBarriers::BeforeRefit(commandList);
    commandList.buildBottomLevelAccelStruct(slot->built, geometries.data(), geometries.size(),
                                            kUpdatableFlags | BuildFlags::PerformUpdate);
    // NVRHI does not keep them alive; the next Submit comes after the list has been executed.
    Hold(geometries, m_impl->released.buffers);
}

const BlasPoolStats& BlasPool::GetStats() const noexcept
{
    return m_impl->stats;
}

} // namespace reality::rhi
