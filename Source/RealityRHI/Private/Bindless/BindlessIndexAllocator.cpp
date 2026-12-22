#include <RealityRHI/Bindless/BindlessIndexAllocator.h>

#include <RealityCore/Assert/Assert.h>
#include <RealityRHI/Swapchain/FramesInFlight.h>

namespace reality::rhi
{

BindlessIndexAllocator::BindlessIndexAllocator(std::uint32_t capacity)
    : m_capacity(capacity)
    , m_isAllocated(kInvalidIndex + 1, false)
{
}

std::uint32_t BindlessIndexAllocator::Allocate()
{
    std::uint32_t index = kInvalidIndex;
    if (!m_free.empty())
    {
        index = m_free.back();
        m_free.pop_back();
        m_isAllocated[index] = true;
    }
    else if (m_nextUnused < m_capacity)
    {
        index = m_nextUnused++;
        m_isAllocated.push_back(true);
    }
    return index;
}

void BindlessIndexAllocator::Release(std::uint32_t index)
{
    const bool isAllocated = index < m_isAllocated.size() && m_isAllocated[index];
    REALITY_ASSERT_MSG(isAllocated, "Releasing a bindless index that is not allocated");
    if (!isAllocated)
    {
        return;
    }
    m_isAllocated[index] = false;
    // One frame more than the GPU may have pending: see BeginFrame in the header.
    m_released.push_back({index, m_frameNumber + 1 + FramesInFlight::kMaxCount});
}

std::span<const std::uint32_t> BindlessIndexAllocator::BeginFrame(std::uint64_t frameNumber)
{
    m_reusable.clear();
    REALITY_ASSERT_MSG(frameNumber >= m_frameNumber, "The frame numbers must not decrease");
    if (frameNumber < m_frameNumber)
    {
        return m_reusable;
    }
    m_frameNumber = frameNumber;

    while (!m_released.empty() && m_released.front().reusableFrame <= frameNumber)
    {
        m_reusable.push_back(m_released.front().index);
        m_released.pop_front();
    }
    m_free.insert(m_free.end(), m_reusable.begin(), m_reusable.end());
    return m_reusable;
}

} // namespace reality::rhi
