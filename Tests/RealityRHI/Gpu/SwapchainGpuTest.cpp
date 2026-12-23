// Needs a display, but the windows of these tests are never shown.

#include "ScopedCVar.h"

#include <RealityRHI/Device/Device.h>
#include <RealityRHI/Device/DeviceDesc.h>
#include <RealityRHI/Device/DeviceMessageCounters.h>
#include <RealityRHI/Platform/Window.h>
#include <RealityRHI/Platform/WindowDesc.h>
#include <RealityRHI/Platform/WindowSystem.h>
#include <RealityRHI/Swapchain/Swapchain.h>

#include <doctest/doctest.h>
#include <nvrhi/nvrhi.h>

#include <cstdint>

using namespace reality::rhi;

namespace
{

struct Fixture
{
    Fixture()
        : windows(WindowSystem::Create(WindowPlatform::Native))
    {
    }

    std::unique_ptr<WindowSystem> windows; // Null without a display.
    DeviceMessageCounters counters;
};

} // namespace

TEST_CASE("A device without a window system has no swapchains")
{
    Fixture fixture;
    if (!fixture.windows)
    {
        MESSAGE("No display: not tested");
        return;
    }
    const auto device = Device::Create({});
    REQUIRE(device);
    const auto window = fixture.windows->OpenWindow({});
    REQUIRE(window);
    CHECK(Swapchain::Create(*device, *window) == nullptr);
}

TEST_CASE("Swapchain of a hidden window, without area and destroyed in the middle of a frame")
{
    Fixture fixture;
    if (!fixture.windows)
    {
        MESSAGE("No display: not tested");
        return;
    }
    const ScopedCVar validation("r.Device.Validation", std::int32_t{2});
    DeviceDesc desc;
    desc.windowSystem = fixture.windows.get();
    desc.messageCounters = &fixture.counters;
    {
        const auto device = Device::Create(desc);
        REQUIRE(device);
        WindowDesc windowDesc;
        windowDesc.visible = false;
        const auto window = fixture.windows->OpenWindow(windowDesc);
        REQUIRE(window);

        for (int repetition = 0; repetition < 3; ++repetition)
        {
            const auto swapchain = Swapchain::Create(*device, *window);
            REQUIRE(swapchain);
            CHECK(swapchain->GetFormat() != nvrhi::Format::UNKNOWN);
            CHECK(swapchain->GetExtent().IsEmpty());
            CHECK(swapchain->BeginFrame({}) == SwapchainStatus::Unavailable);
            CHECK(swapchain->GetGeneration() == 0);

            REQUIRE(swapchain->BeginFrame(window->GetFramebufferSize()) == SwapchainStatus::Ready);
            CHECK(swapchain->GetGeneration() == 1);
            CHECK_FALSE(swapchain->GetExtent().IsEmpty());
            // First without drawing anything, then destroyed without presenting.
            CHECK(swapchain->Present() == SwapchainStatus::Ready);
            CHECK(swapchain->BeginFrame(window->GetFramebufferSize()) == SwapchainStatus::Ready);
        }
    }
    CHECK(fixture.counters.errors == 0);
}
