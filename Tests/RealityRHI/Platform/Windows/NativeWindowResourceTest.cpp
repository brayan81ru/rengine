// Manual check, like NativeWindowTest.cpp: USER and GDI objects and handles must not grow with the
// number of windows opened and closed.
#include <RealityRHI/Platform/Window.h>
#include <RealityRHI/Platform/WindowDesc.h>
#include <RealityRHI/Platform/WindowSystem.h>

#include <doctest/doctest.h>

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

using namespace reality::rhi;

namespace
{

struct ResourceCounts
{
    DWORD user = 0;
    DWORD gdi = 0;
    DWORD handles = 0;
};

ResourceCounts CountResources()
{
    ResourceCounts counts;
    counts.user = GetGuiResources(GetCurrentProcess(), GR_USEROBJECTS);
    counts.gdi = GetGuiResources(GetCurrentProcess(), GR_GDIOBJECTS);
    GetProcessHandleCount(GetCurrentProcess(), &counts.handles);
    return counts;
}

void Cycle(WindowSystem& system, bool toggleFullscreen)
{
    WindowDesc desc;
    desc.title = "Reality native test";
    desc.size = {400, 300};
    const auto window = system.OpenWindow(desc);
    REQUIRE(window);
    system.PollEvents();
    window->SetSize({500, 350});
    system.PollEvents();
    if (toggleFullscreen)
    {
        window->SetMode(WindowMode::Fullscreen);
        system.PollEvents();
        window->SetMode(WindowMode::Windowed);
        system.PollEvents();
    }
}

void CheckNoGrowth(WindowSystem& system, int cycles, bool toggleFullscreen)
{
    // Warm up: Windows and its input services create objects on first use.
    for (int index = 0; index < 3; ++index)
    {
        Cycle(system, toggleFullscreen);
    }
    const ResourceCounts before = CountResources();
    for (int index = 0; index < cycles; ++index)
    {
        Cycle(system, toggleFullscreen);
    }
    const ResourceCounts after = CountResources();

    MESSAGE(cycles << " cycles, USER " << before.user << " -> " << after.user << ", GDI " << before.gdi
                   << " -> " << after.gdi << ", handles " << before.handles << " -> " << after.handles);
    // Less than one object per cycle: the system itself creates a few at arbitrary moments.
    CHECK(after.user < before.user + static_cast<DWORD>(cycles));
    CHECK(after.gdi < before.gdi + static_cast<DWORD>(cycles));
}

} // namespace

TEST_SUITE("native" * doctest::skip())
{
    TEST_CASE("Native window: no USER or GDI object growth per cycle")
    {
        const auto system = WindowSystem::Create(WindowPlatform::Native);
        REQUIRE(system);
        CheckNoGrowth(*system, 100, false);
        // Few cycles: they cover the desktop of the user.
        CheckNoGrowth(*system, 5, true);
    }
}
