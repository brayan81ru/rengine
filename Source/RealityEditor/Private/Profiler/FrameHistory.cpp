#include <RealityEditor/Profiler/FrameHistory.h>

#include <RealityCore/Assert/Assert.h>

#include <algorithm>

namespace reality::editor
{

void FrameHistory::Add(float milliseconds) noexcept
{
    m_values[m_next] = milliseconds;
    m_next = (m_next + 1) % kCapacity;
    m_count = std::min(m_count + 1, kCapacity);
}

void FrameHistory::Clear() noexcept
{
    m_next = 0;
    m_count = 0;
}

float FrameHistory::Get(std::size_t index) const noexcept
{
    REALITY_ASSERT(index < m_count);
    return m_values[(m_next + kCapacity - m_count + index) % kCapacity];
}

float FrameHistory::GetLast() const noexcept
{
    return m_count != 0 ? Get(m_count - 1) : 0.0f;
}

float FrameHistory::GetAverage() const noexcept
{
    float sum = 0.0f;
    for (std::size_t i = 0; i < m_count; ++i)
    {
        sum += Get(i);
    }
    return m_count != 0 ? sum / static_cast<float>(m_count) : 0.0f;
}

float FrameHistory::GetMax() const noexcept
{
    float largest = 0.0f;
    for (std::size_t i = 0; i < m_count; ++i)
    {
        largest = std::max(largest, Get(i));
    }
    return largest;
}

} // namespace reality::editor
