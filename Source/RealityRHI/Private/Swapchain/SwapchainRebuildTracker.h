#pragma once

#include "Swapchain/SwapchainRequest.h"

namespace reality::rhi
{

// Decides when the native swapchain must be created again. Does not call Vulkan.
//
// Requests are compared with each other and never with the resulting extent, which may legitimately
// differ from the requested one forever.
class SwapchainRebuildTracker
{
public:
    // True before the first OnRebuilt, after OnOutOfDate, after an OnSuboptimal that counts, or if the
    // request is not the one of the last OnRebuilt.
    bool NeedsRebuild(const SwapchainRequest& request) const noexcept;

    // A swapchain was created for the request. Not called if the creation failed or was postponed, so
    // the rebuild stays pending.
    void OnRebuilt(const SwapchainRequest& request) noexcept;

    void OnOutOfDate() noexcept;

    // The images still work, but do not match the surface. Ignored if the last rebuild had no other
    // reason than being suboptimal: some systems report it permanently, and it would rebuild in every
    // frame. A rebuild for any other reason makes it count again.
    void OnSuboptimal() noexcept;

private:
    SwapchainRequest m_built;
    bool m_isOutOfDate = true;
    bool m_isSuboptimal = false;
    bool m_ignoresSuboptimal = false;
};

} // namespace reality::rhi
