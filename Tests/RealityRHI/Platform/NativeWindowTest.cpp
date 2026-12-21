// Manual check with the real window system. Skipped by default, since it needs a display and
// briefly covers it:  RealityRHITests --test-suite=native --no-skip
#include "CountingGlfwAllocator.h"

#include <RealityRHI/Platform/Window.h>
#include <RealityRHI/Platform/WindowDesc.h>
#include <RealityRHI/Platform/WindowSystem.h>

#include <doctest/doctest.h>

#include <chrono>
#include <thread>

using namespace reality::rhi;

namespace
{

// The window system applies changes asynchronously: keep polling for a moment.
bool PumpUntilResized(WindowSystem& system, const Window& window)
{
    bool isResized = false;
    for (int attempt = 0; attempt < 20; ++attempt)
    {
        for (const WindowEvent& event : system.PollEvents())
        {
            isResized |= event == WindowEvent{window.GetId(), WindowEventType::FramebufferResized};
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
    }
    return isResized;
}

} // namespace

TEST_SUITE("native" * doctest::skip())
{
    TEST_CASE("Native window: open, resize, toggle fullscreen and close")
    {
        const CountingGlfwAllocator allocator;
        {
            const auto system = WindowSystem::Create(WindowPlatform::Native);
            REQUIRE(system);
            WindowDesc desc;
            desc.title = "Reality native test";
            const auto window = system->OpenWindow(desc);
            REQUIRE(window);
            PumpUntilResized(*system, *window);
            const Extent2D initial = window->GetSize();

            window->SetSize({640, 480});
            CHECK(PumpUntilResized(*system, *window));
            CHECK(window->GetSize() == Extent2D{640, 480});

            window->SetMode(WindowMode::Fullscreen);
            CHECK(PumpUntilResized(*system, *window));
            const Extent2D fullscreen = window->GetSize();
            MESSAGE("initial " << initial.width << "x" << initial.height << ", fullscreen "
                               << fullscreen.width << "x" << fullscreen.height);
            CHECK(fullscreen.width > 640);

            window->SetMode(WindowMode::Windowed);
            CHECK(PumpUntilResized(*system, *window));
            CHECK(window->GetSize() == Extent2D{640, 480});

            window->RequestClose();
            bool isCloseRequested = false;
            for (const WindowEvent& event : system->PollEvents())
            {
                isCloseRequested |= event.type == WindowEventType::CloseRequested;
            }
            CHECK(isCloseRequested);
        }
        CHECK(allocator.GetTotalAllocations() > 0);
        CHECK(allocator.GetLiveBlocks() == 0);
    }
}
