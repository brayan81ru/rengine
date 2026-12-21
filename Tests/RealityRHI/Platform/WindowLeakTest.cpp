#include "CountingGlfwAllocator.h"

#include <RealityRHI/Platform/Window.h>
#include <RealityRHI/Platform/WindowDesc.h>
#include <RealityRHI/Platform/WindowSystem.h>

#include <doctest/doctest.h>

#include <cstddef>

using namespace reality::rhi;

TEST_CASE("Opening, resizing and closing windows does not leak")
{
    const CountingGlfwAllocator allocator;
    {
        const auto system = WindowSystem::Create(WindowPlatform::Headless);
        REQUIRE(system);

        const auto cycle = [&system]
        {
            const auto window = system->OpenWindow(WindowDesc{});
            REQUIRE(window);
            window->SetTitle("a different title");
            window->SetSize({640, 480});
            window->SetMode(WindowMode::Fullscreen);
            system->PollEvents();
            window->SetMode(WindowMode::Windowed);
            window->RequestClose();
            system->PollEvents();
        };

        // The first cycle fills the caches GLFW keeps until it terminates.
        cycle();
        const std::size_t baseline = allocator.GetLiveBlocks();
        for (int index = 0; index < 100; ++index)
        {
            cycle();
        }
        CHECK(allocator.GetLiveBlocks() == baseline);
    }
    CHECK(allocator.GetTotalAllocations() > 100);
    CHECK(allocator.GetLiveBlocks() == 0);
}

TEST_CASE("Creating and destroying the window system does not leak")
{
    const CountingGlfwAllocator allocator;
    for (int index = 0; index < 100; ++index)
    {
        const auto system = WindowSystem::Create(WindowPlatform::Headless);
        REQUIRE(system);
        const auto window = system->OpenWindow(WindowDesc{});
        REQUIRE(window);
    }
    CHECK(allocator.GetLiveBlocks() == 0);
}
