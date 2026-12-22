#include <RealityRHI/Swapchain/FramesInFlight.h>

#include "RhiLogCategories.h"

#include <RealityCore/Assert/Assert.h>
#include <RealityCore/CVar/CVar.h>
#include <RealityCore/Log/Log.h>
#include <RealityRHI/Device/Device.h>
#include <RealityRHI/Device/DeviceCaps.h>

#include <algorithm>
#include <exception>

namespace reality::rhi
{

namespace
{

core::CVar<std::int32_t> CVarFramesInFlight(
    "r.FramesInFlight", 2, "Frames the GPU may have pending, counting the one being prepared: 1 to 3.");

} // namespace

FramesInFlight::FramesInFlight(Device& device)
    : m_device(device)
{
    nvrhi::IDevice& nvrhiDevice = device.GetNvrhi();
    const DeviceCaps& caps = device.GetCaps();
    const std::array<bool, kQueueCount> hasQueue{true, caps.Has(DeviceFeature::AsyncComputeQueue),
                                                 caps.Has(DeviceFeature::CopyQueue)};
    static_assert(static_cast<int>(nvrhi::CommandQueue::Graphics) == 0 &&
                  static_cast<int>(nvrhi::CommandQueue::Compute) == 1 &&
                  static_cast<int>(nvrhi::CommandQueue::Copy) == 2);
    for (Slot& slot : m_slots)
    {
        for (std::size_t queue = 0; queue < kQueueCount; ++queue)
        {
            if (hasQueue[queue])
            {
                slot.queries[queue] = nvrhiDevice.createEventQuery();
            }
        }
    }
}

FramesInFlight::~FramesInFlight() = default;

bool FramesInFlight::Begin()
{
    REALITY_ASSERT_MSG(!m_isFrameOpen, "Begin without ending the previous frame");
    if (m_isFrameOpen)
    {
        return true;
    }

    const auto count = static_cast<std::uint32_t>(
        std::clamp(CVarFramesInFlight.Get(), 1, static_cast<std::int32_t>(kMaxCount)));
    const auto slot = static_cast<std::uint32_t>(m_frameNumber % count);
    try
    {
        if (count != m_count)
        {
            for (Slot& pending : m_slots)
            {
                WaitForSlot(pending);
            }
            m_count = count;
        }
        WaitForSlot(m_slots[slot]);
        m_device.GetNvrhi().runGarbageCollection();
    }
    catch (const std::exception& error)
    {
        REALITY_LOG(LogRHI, Error, "Waiting for a frame failed: {}", error.what());
        return false;
    }

    m_slot = slot;
    ++m_frameNumber;
    m_isFrameOpen = true;
    return true;
}

void FramesInFlight::End()
{
    REALITY_ASSERT_MSG(m_isFrameOpen, "End without a successful Begin");
    if (!m_isFrameOpen)
    {
        return;
    }

    nvrhi::IDevice& device = m_device.GetNvrhi();
    for (std::size_t queue = 0; queue < kQueueCount; ++queue)
    {
        const nvrhi::EventQueryHandle& query = m_slots[m_slot].queries[queue];
        if (query)
        {
            // Begin already reset it, but a query can only be set once between resets.
            device.resetEventQuery(query);
            device.setEventQuery(query, static_cast<nvrhi::CommandQueue>(queue));
        }
    }
    m_isFrameOpen = false;
}

void FramesInFlight::WaitForSlot(Slot& slot)
{
    nvrhi::IDevice& device = m_device.GetNvrhi();
    for (const nvrhi::EventQueryHandle& query : slot.queries)
    {
        if (query)
        {
            // Returns at once if it was never set.
            device.waitEventQuery(query);
            device.resetEventQuery(query);
        }
    }
}

} // namespace reality::rhi
