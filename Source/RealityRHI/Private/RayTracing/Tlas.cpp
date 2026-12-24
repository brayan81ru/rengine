#include <RealityRHI/RayTracing/Tlas.h>

#include "../RhiLogCategories.h"
#include "AccelStructBarriers.h"

#include <RealityCore/Assert/Assert.h>
#include <RealityCore/Log/Log.h>
#include <RealityRHI/Device/Device.h>
#include <RealityRHI/RayTracing/RayTracingSupport.h>

#include <algorithm>
#include <exception>
#include <utility>

namespace reality::rhi
{

namespace
{

// The smallest structure, so that a scene that is being loaded does not create one for each new instance.
constexpr std::uint32_t kMinCapacity = 64;
// Vulkan does not guarantee more (maxInstanceCount).
constexpr std::uint32_t kMaxCapacity = (1u << 24) - 1;

constexpr auto kBuildFlags = nvrhi::rt::AccelStructBuildFlags::PreferFastTrace;

} // namespace

std::unique_ptr<Tlas> Tlas::Create(Device& device, std::string debugName)
{
    REALITY_ASSERT(RayTracingSupport::IsSupported(device.GetCaps()));
    if (!RayTracingSupport::IsSupported(device.GetCaps()))
    {
        return nullptr;
    }
    std::unique_ptr<Tlas> tlas(new Tlas(device, std::move(debugName)));
    if (!tlas->Reserve(kMinCapacity))
    {
        return nullptr;
    }
    return tlas;
}

Tlas::Tlas(Device& device, std::string debugName) noexcept
    : m_device(device)
    , m_debugName(std::move(debugName))
{
}

bool Tlas::Reserve(std::uint32_t instanceCount)
{
    if (instanceCount <= m_capacity)
    {
        return true;
    }
    if (instanceCount > kMaxCapacity)
    {
        REALITY_LOG(LogRHI, Error, "TLAS '{}': {} instances are more than the {} possible", m_debugName,
                    instanceCount, kMaxCapacity);
        return false;
    }
    // Twice as large at least, so that a scene that grows does not create one in each frame.
    const std::uint32_t capacity =
        std::min(std::max({instanceCount, m_capacity * 2, kMinCapacity}), kMaxCapacity);
    try
    {
        nvrhi::IDevice& device = m_device.GetNvrhi();
        const nvrhi::BufferHandle instances = device.createBuffer(
            nvrhi::BufferDesc()
                .setByteSize(std::uint64_t{capacity} * sizeof(nvrhi::rt::IndirectInstanceDesc))
                .setIsAccelStructBuildInput(true)
                .setDebugName(m_debugName + " instances")
                .enableAutomaticStateTracking(nvrhi::ResourceStates::AccelStructBuildInput));
        nvrhi::rt::AccelStructDesc desc;
        desc.isTopLevel = true;
        desc.topLevelMaxInstances = capacity;
        desc.buildFlags = kBuildFlags;
        desc.debugName = m_debugName;
        const nvrhi::rt::AccelStructHandle accelStruct =
            instances ? device.createAccelStruct(desc) : nvrhi::rt::AccelStructHandle();
        if (!accelStruct)
        {
            REALITY_LOG(LogRHI, Error, "TLAS '{}': no memory for {} instances", m_debugName, capacity);
            return false;
        }
        m_instances = instances;
        m_accelStruct = accelStruct;
        m_capacity = capacity;
    }
    catch (const std::exception& error)
    {
        REALITY_LOG(LogRHI, Error, "TLAS '{}': creating it for {} instances failed: {}", m_debugName, capacity,
                    error.what());
        return false;
    }
    return true;
}

void Tlas::Build(nvrhi::ICommandList& commandList, std::span<const nvrhi::rt::IndirectInstanceDesc> instances)
{
    REALITY_ASSERT(instances.size() <= m_capacity);
    if (instances.size() > m_capacity)
    {
        return;
    }
    // Copies are not allowed inside of a render pass.
    commandList.clearState();
    if (!instances.empty())
    {
        commandList.writeBuffer(m_instances, instances.data(), instances.size_bytes());
    }
    AccelStructBarriers::BeforeTopLevelBuild(commandList);
    commandList.buildTopLevelAccelStructFromBuffer(m_accelStruct, m_instances, 0, instances.size(), kBuildFlags);
}

} // namespace reality::rhi
