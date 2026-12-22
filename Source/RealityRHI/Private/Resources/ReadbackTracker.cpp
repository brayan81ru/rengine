#include <RealityRHI/Resources/ReadbackTracker.h>

#include "RhiLogCategories.h"

#include <RealityCore/Assert/Assert.h>
#include <RealityCore/Log/Log.h>
#include <RealityRHI/Device/Device.h>

#include <exception>

namespace reality::rhi
{

ReadbackTracker::ReadbackTracker(Device& device)
    : m_device(device)
    , m_query(device.GetNvrhi().createEventQuery())
{
}

bool ReadbackTracker::CanRecord() const
{
    return m_state == State::Idle || IsReady();
}

void ReadbackTracker::MarkRecorded()
{
    REALITY_ASSERT_MSG(CanRecord(), "Recording over a copy that has not finished");
    m_state = State::Recorded;
}

void ReadbackTracker::MarkSubmitted(nvrhi::CommandQueue queue)
{
    REALITY_ASSERT_MSG(m_state == State::Recorded, "MarkSubmitted without a recorded copy");
    if (m_state != State::Recorded)
    {
        return;
    }
    nvrhi::IDevice& device = m_device.GetNvrhi();
    // A query can only be set once between resets.
    device.resetEventQuery(m_query);
    device.setEventQuery(m_query, queue);
    m_state = State::Submitted;
}

bool ReadbackTracker::IsReady() const
{
    if (m_state != State::Submitted)
    {
        return false;
    }
    try
    {
        return m_device.GetNvrhi().pollEventQuery(m_query);
    }
    catch (const std::exception& error)
    {
        REALITY_LOG(LogRHI, Error, "Checking a readback failed: {}", error.what());
        return false;
    }
}

void ReadbackTracker::Reset()
{
    m_state = State::Idle;
}

} // namespace reality::rhi
