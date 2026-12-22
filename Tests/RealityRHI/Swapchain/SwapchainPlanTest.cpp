#include "Swapchain/SurfaceSupport.h"
#include "Swapchain/SwapchainPlan.h"
#include "Swapchain/SwapchainRequest.h"

#include <doctest/doctest.h>

using namespace reality::rhi;

namespace
{

SurfaceSupport MakeSupport()
{
    SurfaceSupport support;
    support.capabilities.minImageCount = 2;
    support.capabilities.maxImageCount = 8;
    support.capabilities.currentExtent = {800, 600};
    support.capabilities.minImageExtent = {1, 1};
    support.capabilities.maxImageExtent = {4096, 4096};
    support.capabilities.currentTransform = VK_SURFACE_TRANSFORM_IDENTITY_BIT_KHR;
    support.capabilities.supportedCompositeAlpha = VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR;
    support.presentModes = {VK_PRESENT_MODE_FIFO_KHR, VK_PRESENT_MODE_MAILBOX_KHR,
                            VK_PRESENT_MODE_IMMEDIATE_KHR};
    return support;
}

SwapchainRequest MakeRequest()
{
    SwapchainRequest request;
    request.framebufferSize = {1024, 768};
    request.imageCount = 3;
    return request;
}

} // namespace

TEST_CASE("The extent of the surface wins over the requested one")
{
    const auto plan = SwapchainPlan::Build(MakeSupport(), MakeRequest());
    REQUIRE(plan);
    CHECK(plan->extent.width == 800);
    CHECK(plan->extent.height == 600);
    CHECK(plan->imageCount == 3);
    CHECK(plan->presentMode == VK_PRESENT_MODE_FIFO_KHR);
}

TEST_CASE("A surface without extent takes the requested one, clamped")
{
    SurfaceSupport support = MakeSupport();
    support.capabilities.currentExtent = {0xFFFFFFFF, 0xFFFFFFFF};
    support.capabilities.maxImageExtent = {1000, 4096};
    support.capabilities.minImageExtent = {1, 800};
    const auto plan = SwapchainPlan::Build(support, MakeRequest());
    REQUIRE(plan);
    CHECK(plan->extent.width == 1000);
    CHECK(plan->extent.height == 800);
}

TEST_CASE("No plan without an area to present to")
{
    SwapchainRequest empty = MakeRequest();
    empty.framebufferSize = {};
    CHECK_FALSE(SwapchainPlan::Build(MakeSupport(), empty));

    SurfaceSupport minimized = MakeSupport();
    minimized.capabilities.currentExtent = {0, 0};
    minimized.capabilities.maxImageExtent = {0, 0};
    CHECK_FALSE(SwapchainPlan::Build(minimized, MakeRequest()));

    minimized.capabilities.currentExtent = {0xFFFFFFFF, 0xFFFFFFFF};
    CHECK_FALSE(SwapchainPlan::Build(minimized, MakeRequest()));
}

TEST_CASE("The image count stays within the limits of the surface")
{
    SurfaceSupport support = MakeSupport();
    SwapchainRequest request = MakeRequest();
    request.imageCount = 1;
    CHECK(SwapchainPlan::Build(support, request)->imageCount == 2);
    request.imageCount = 100;
    CHECK(SwapchainPlan::Build(support, request)->imageCount == 8);
    support.capabilities.maxImageCount = 0;
    CHECK(SwapchainPlan::Build(support, request)->imageCount == 100);
}

TEST_CASE("Present modes fall back in order, and FIFO always exists")
{
    SurfaceSupport support = MakeSupport();
    SwapchainRequest request = MakeRequest();
    const auto modeOf = [&](VSyncMode vsync)
    {
        request.vsync = vsync;
        return SwapchainPlan::Build(support, request)->presentMode;
    };
    CHECK(modeOf(VSyncMode::Off) == VK_PRESENT_MODE_IMMEDIATE_KHR);
    CHECK(modeOf(VSyncMode::On) == VK_PRESENT_MODE_FIFO_KHR);
    CHECK(modeOf(VSyncMode::Mailbox) == VK_PRESENT_MODE_MAILBOX_KHR);

    support.presentModes = {VK_PRESENT_MODE_MAILBOX_KHR};
    CHECK(modeOf(VSyncMode::Off) == VK_PRESENT_MODE_MAILBOX_KHR);

    support.presentModes = {};
    CHECK(modeOf(VSyncMode::Off) == VK_PRESENT_MODE_FIFO_KHR);
    CHECK(modeOf(VSyncMode::Mailbox) == VK_PRESENT_MODE_FIFO_KHR);
}

TEST_CASE("Composite alpha: opaque, inherit or else the lowest supported")
{
    SurfaceSupport support = MakeSupport();
    const auto alphaOf = [&](VkCompositeAlphaFlagsKHR supported)
    {
        support.capabilities.supportedCompositeAlpha = supported;
        return SwapchainPlan::Build(support, MakeRequest())->compositeAlpha;
    };
    CHECK(alphaOf(VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR | VK_COMPOSITE_ALPHA_INHERIT_BIT_KHR) ==
          VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR);
    CHECK(alphaOf(VK_COMPOSITE_ALPHA_PRE_MULTIPLIED_BIT_KHR | VK_COMPOSITE_ALPHA_INHERIT_BIT_KHR) ==
          VK_COMPOSITE_ALPHA_INHERIT_BIT_KHR);
    CHECK(alphaOf(VK_COMPOSITE_ALPHA_PRE_MULTIPLIED_BIT_KHR |
                  VK_COMPOSITE_ALPHA_POST_MULTIPLIED_BIT_KHR) ==
          VK_COMPOSITE_ALPHA_PRE_MULTIPLIED_BIT_KHR);
}
