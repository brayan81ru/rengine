#include <RealityCore/Memory/FrameAllocator.h>

#include <RealityCore/Assert/Assert.h>

#include <algorithm>

namespace reality::core
{

FrameAllocator::FrameAllocator(std::size_t capacityPerFrame, std::size_t frameCount)
{
    REALITY_ASSERT_MSG(frameCount > 0, "frameCount must not be zero");
    // At least one block, so that a handler that continues leaves a usable object.
    const std::size_t count = std::max<std::size_t>(frameCount, 1);
    m_frames.reserve(count);
    for (std::size_t i = 0; i < count; ++i)
    {
        m_frames.push_back(std::make_unique<LinearAllocator>(capacityPerFrame));
    }
}

void FrameAllocator::BeginFrame() noexcept
{
    m_current = (m_current + 1) % m_frames.size();
    m_frames[m_current]->Reset();
}

void* FrameAllocator::Allocate(std::size_t size, std::size_t alignment) noexcept
{
    return m_frames[m_current]->Allocate(size, alignment);
}

const MemoryStats& FrameAllocator::GetStats() const noexcept
{
    return m_frames[m_current]->GetStats();
}

} // namespace reality::core
