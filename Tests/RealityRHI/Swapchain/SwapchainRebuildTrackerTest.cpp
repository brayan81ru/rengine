#include "Swapchain/SwapchainRebuildTracker.h"

#include <doctest/doctest.h>

using namespace reality::rhi;

namespace
{

const SwapchainRequest kRequest{{800, 600}, VSyncMode::On, 3};

} // namespace

TEST_CASE("Rebuilds until one succeeds, and then only when something changes")
{
    SwapchainRebuildTracker tracker;
    CHECK(tracker.NeedsRebuild(kRequest));
    CHECK(tracker.NeedsRebuild({}));
    tracker.OnRebuilt(kRequest);
    CHECK_FALSE(tracker.NeedsRebuild(kRequest));

    SwapchainRequest other = kRequest;
    other.vsync = VSyncMode::Off;
    CHECK(tracker.NeedsRebuild(other));

    tracker.OnOutOfDate();
    CHECK(tracker.NeedsRebuild(kRequest));
    tracker.OnRebuilt(kRequest);
    CHECK_FALSE(tracker.NeedsRebuild(kRequest));
}

TEST_CASE("A permanently suboptimal surface does not rebuild every frame")
{
    SwapchainRebuildTracker tracker;
    tracker.OnRebuilt(kRequest);
    tracker.OnSuboptimal();
    CHECK(tracker.NeedsRebuild(kRequest));
    tracker.OnRebuilt(kRequest);

    tracker.OnSuboptimal();
    CHECK_FALSE(tracker.NeedsRebuild(kRequest));

    // A rebuild for another reason makes it count again.
    tracker.OnOutOfDate();
    tracker.OnRebuilt(kRequest);
    tracker.OnSuboptimal();
    CHECK(tracker.NeedsRebuild(kRequest));
}
