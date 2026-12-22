// Needs a display: it opens a window, resizes, minimizes and hides it, and goes fullscreen at most
// twice. REALITY_SWAPCHAIN_TEST_SECONDS sets how long the long test runs (600 for the acceptance).
#include "ScopedCVar.h"

#include "Platform/Glfw/WindowImpl.h"

#include <RealityRHI/Device/Device.h>
#include <RealityRHI/Device/DeviceDesc.h>
#include <RealityRHI/Device/DeviceMessageCounters.h>
#include <RealityRHI/Platform/Window.h>
#include <RealityRHI/Platform/WindowDesc.h>
#include <RealityRHI/Platform/WindowSystem.h>
#include <RealityRHI/Swapchain/FramesInFlight.h>
#include <RealityRHI/Swapchain/Swapchain.h>

#include <doctest/doctest.h>
#include <nvrhi/nvrhi.h>
#include <nvrhi/utils.h>

#include <GLFW/glfw3.h>

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <cstdlib>
#include <thread>

using namespace reality::rhi;

namespace
{

using Clock = std::chrono::steady_clock;

double TestSeconds()
{
#if defined(_MSC_VER)
#pragma warning(push)
#pragma warning(disable : 4996) // getenv: single threaded here.
#endif
    const char* text = std::getenv("REALITY_SWAPCHAIN_TEST_SECONDS");
#if defined(_MSC_VER)
#pragma warning(pop)
#endif
    const double seconds = text != nullptr ? std::atof(text) : 0.0;
    return seconds > 0.0 ? seconds : 5.0;
}

// Clears the back buffer, sometimes through other states, with framebuffers of the current images.
class Painter
{
public:
    explicit Painter(Device& device)
        : m_device(device.GetNvrhi())
        , m_commands(m_device.createCommandList())
    {
    }

    void Draw(const Swapchain& swapchain, std::uint64_t frame)
    {
        nvrhi::ITexture* backBuffer = swapchain.GetBackBuffer();
        REQUIRE(backBuffer != nullptr);
        const Extent2D extent = swapchain.GetExtent();
        REQUIRE(backBuffer->getDesc().width == extent.width);
        REQUIRE(backBuffer->getDesc().height == extent.height);
        REQUIRE(backBuffer->getDesc().format == swapchain.GetFormat());

        // Keeps the framebuffer of the previous frame alive while it may be in flight, and drops it
        // when the images change.
        m_framebuffer = m_device.createFramebuffer(
            nvrhi::FramebufferDesc().addColorAttachment(backBuffer));
        REQUIRE(m_framebuffer);

        const float phase = static_cast<float>(frame % 240) / 240.0f;
        m_commands->open();
        if (frame % 4 == 0)
        {
            m_commands->setTextureState(backBuffer, nvrhi::AllSubresources,
                                        nvrhi::ResourceStates::RenderTarget);
            m_commands->commitBarriers();
        }
        nvrhi::utils::ClearColorAttachment(m_commands, m_framebuffer, 0,
                                           nvrhi::Color(phase, 0.2f, 1.0f - phase, 1.0f));
        m_commands->close();
        m_device.executeCommandList(m_commands);
    }

private:
    nvrhi::IDevice& m_device;
    nvrhi::CommandListHandle m_commands;
    nvrhi::FramebufferHandle m_framebuffer;
};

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

TEST_CASE("Swapchain clears and presents while the window and the settings change")
{
    Fixture fixture;
    if (!fixture.windows)
    {
        MESSAGE("No display: not tested");
        return;
    }
    const double seconds = TestSeconds();
    const ScopedCVar validation("r.Device.Validation", std::int32_t{2});
    ScopedCVar vsync("r.Swapchain.VSync", std::int32_t{1});
    ScopedCVar imageCount("r.Swapchain.ImageCount", std::int32_t{3});
    ScopedCVar framesInFlight("r.FramesInFlight", std::int32_t{2});

    std::uint64_t presented = 0;
    std::uint64_t unavailable = 0;
    std::uint64_t generations = 0;
    DeviceDesc desc;
    desc.windowSystem = fixture.windows.get();
    desc.messageCounters = &fixture.counters;
    {
        const auto device = Device::Create(desc);
        REQUIRE(device);
        REQUIRE(device->GetValidationLevel() == ValidationLevel::Synchronization);
        WindowDesc windowDesc;
        windowDesc.title = "Reality swapchain test";
        const auto window = fixture.windows->OpenWindow(windowDesc);
        REQUIRE(window);
        GLFWwindow* const handle = window->GetImpl().handle;
        glfwSetWindowAttrib(handle, GLFW_FOCUS_ON_SHOW, GLFW_FALSE);
        const auto swapchain = Swapchain::Create(*device, *window);
        REQUIRE(swapchain);
        FramesInFlight frames(*device);
        Painter painter(*device);

        constexpr double kStepSeconds = 0.2;
        constexpr int kStepCount = 20;
        const Clock::time_point start = Clock::now();
        const auto elapsed = [&]
        { return std::chrono::duration<double>(Clock::now() - start).count(); };
        std::int64_t lastStep = -1;
        std::uint32_t burst = 0;
        int fullscreenUses = 0;
        double nextReport = 60.0;
        Extent2D lastSize = window->GetFramebufferSize();

        while (elapsed() < seconds)
        {
            // One step at a time: a slow frame, as when restoring the window, must not skip actions.
            const bool isStepDue = static_cast<std::int64_t>(elapsed() / kStepSeconds) > lastStep;
            if (isStepDue)
            {
                ++lastStep;
            }
            const int action = static_cast<int>(lastStep % kStepCount);
            if (isStepDue)
            {
                switch (action)
                {
                case 0: window->SetSize({800, 600}); break;
                case 1: vsync.Set(std::int32_t{0}); break;
                case 2: window->SetSize({640, 360}); break;
                case 3: framesInFlight.Set(std::int32_t{1}); break;
                case 4: imageCount.Set(std::int32_t{2}); break;
                case 6: glfwIconifyWindow(handle); break;
                case 8: glfwRestoreWindow(handle); break;
                case 9: vsync.Set(std::int32_t{2}); break;
                case 10:
                    if (fullscreenUses == 0 || (fullscreenUses == 1 && elapsed() > seconds / 2))
                    {
                        ++fullscreenUses;
                        window->SetMode(WindowMode::Fullscreen);
                    }
                    break;
                case 12:
                    window->SetMode(WindowMode::Windowed);
                    break;
                case 13: framesInFlight.Set(std::int32_t{3}); break;
                case 14: imageCount.Set(std::int32_t{4}); break;
                case 15: glfwHideWindow(handle); break;
                case 16: window->Show(); break;
                case 17: vsync.Set(std::int32_t{1}); break;
                case 18: framesInFlight.Set(std::int32_t{2}); break;
                case 19: imageCount.Set(std::int32_t{3}); break;
                default: break;
                }
            }
            // As while the user drags a border: a new size every few frames.
            if (action == 5 && ++burst % 3 == 0)
            {
                window->SetSize({500 + (burst % 200), 400 + (burst % 100)});
            }

            REQUIRE(frames.Begin());
            fixture.windows->PollEvents();
            Extent2D size = window->GetFramebufferSize();
            if (!size.IsEmpty())
            {
                lastSize = size;
            }
            else if (action == 7)
            {
                // A size that is out of date, as another thread could give.
                size = lastSize;
            }
            const std::uint64_t generation = swapchain->GetGeneration();
            const SwapchainStatus status = swapchain->BeginFrame(size);
            REQUIRE((status == SwapchainStatus::Ready || status == SwapchainStatus::Unavailable));
            if (status == SwapchainStatus::Ready)
            {
                REQUIRE(swapchain->GetGeneration() >= generation);
                if (presented % 31 != 30)
                {
                    painter.Draw(*swapchain, presented);
                }
                const SwapchainStatus presentStatus = swapchain->Present();
                REQUIRE(presentStatus == SwapchainStatus::Ready);
                ++presented;
            }
            else
            {
                ++unavailable;
                std::this_thread::sleep_for(std::chrono::milliseconds(5));
            }
            frames.End();

            if (elapsed() >= nextReport)
            {
                nextReport += 60.0;
                MESSAGE("t=", elapsed(), " s, frames ", presented, ", generations ",
                        swapchain->GetGeneration(), ", errors ", fixture.counters.errors.load());
            }
        }
        generations = swapchain->GetGeneration();
        CHECK(fullscreenUses >= 1);
    }
    MESSAGE("seconds ", seconds, ", presented frames ", presented, ", unavailable ", unavailable,
            ", generations ", generations, ", errors ", fixture.counters.errors.load(), ", warnings ",
            fixture.counters.warnings.load());
    CHECK(presented >= static_cast<std::uint64_t>(seconds * 10));
    CHECK(generations >= std::max<std::uint64_t>(10, static_cast<std::uint64_t>(seconds)));
    CHECK(fixture.counters.errors == 0);
}
