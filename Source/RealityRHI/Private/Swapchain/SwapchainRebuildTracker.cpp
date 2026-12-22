#include "Swapchain/SwapchainRebuildTracker.h"

namespace reality::rhi
{

bool SwapchainRebuildTracker::NeedsRebuild(const SwapchainRequest& request) const noexcept
{
    // m_isOutOfDate is also true before the first OnRebuilt.
    return m_isOutOfDate || m_isSuboptimal || request != m_built;
}

void SwapchainRebuildTracker::OnRebuilt(const SwapchainRequest& request) noexcept
{
    m_ignoresSuboptimal = m_isSuboptimal && !m_isOutOfDate && request == m_built;
    m_built = request;
    m_isOutOfDate = false;
    m_isSuboptimal = false;
}

void SwapchainRebuildTracker::OnOutOfDate() noexcept
{
    m_isOutOfDate = true;
}

void SwapchainRebuildTracker::OnSuboptimal() noexcept
{
    if (!m_ignoresSuboptimal)
    {
        m_isSuboptimal = true;
    }
}

} // namespace reality::rhi
