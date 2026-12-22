#include "../../RealityCore/ScopedAssertRecorder.h"

#include <RealityRHI/Platform/Window.h>
#include <RealityRHI/Platform/WindowDesc.h>
#include <RealityRHI/Platform/WindowSystem.h>

#include <doctest/doctest.h>

#include <algorithm>
#include <memory>
#include <span>
#include <thread>

using namespace reality::rhi;

namespace
{

// The only monitor the headless platform emulates.
constexpr Extent2D kMonitorSize{1920, 1080};
constexpr Extent2D kDefaultSize{1280, 720};

std::unique_ptr<WindowSystem> CreateHeadless()
{
    auto system = WindowSystem::Create(WindowPlatform::Headless);
    REQUIRE(system);
    return system;
}

WindowDesc SizedDesc(Extent2D size)
{
    WindowDesc desc;
    desc.size = size;
    return desc;
}

std::unique_ptr<Window> Open(WindowSystem& system, const WindowDesc& desc = {})
{
    auto window = system.OpenWindow(desc);
    REQUIRE(window);
    // Discards the events of the opening.
    system.PollEvents();
    return window;
}

std::ptrdiff_t Count(std::span<const WindowEvent> events, const Window& window, WindowEventType type)
{
    return std::ranges::count(events, WindowEvent{window.GetId(), type});
}

} // namespace

TEST_CASE("Only one window system at a time, and another one afterwards")
{
    auto system = CreateHeadless();
    CHECK(system->GetPlatform() == WindowPlatform::Headless);
    CHECK(WindowSystem::Create(WindowPlatform::Headless) == nullptr);
    system.reset();
    CHECK(CreateHeadless() != nullptr);
}

TEST_CASE("A window starts with the requested state")
{
    const auto system = CreateHeadless();
    const auto window = system->OpenWindow(SizedDesc({800, 600}));
    REQUIRE(window);
    CHECK(window->GetId() != WindowId::Invalid);
    CHECK(window->GetSize() == Extent2D{800, 600});
    CHECK(window->GetFramebufferSize() == Extent2D{800, 600});
    CHECK(window->GetMode() == WindowMode::Windowed);
    CHECK(window->IsFocused());
    CHECK_FALSE(window->IsIconified());

    const auto events = system->PollEvents();
    CHECK(Count(events, *window, WindowEventType::FocusGained) == 1);
    CHECK(Count(events, *window, WindowEventType::FramebufferResized) == 0);
}

TEST_CASE("Content scale: 1 without a display, in both modes")
{
    const auto system = CreateHeadless();
    const auto window = Open(*system);
    CHECK(window->GetContentScale() == 1.0f);
    window->SetMode(WindowMode::Fullscreen);
    CHECK(window->GetContentScale() == 1.0f);
}

TEST_CASE("A hidden window is focused when it is shown")
{
    const auto system = CreateHeadless();
    WindowDesc desc;
    desc.visible = false;
    const auto window = system->OpenWindow(desc);
    REQUIRE(window);
    CHECK(system->PollEvents().empty());
    window->Show();
    CHECK(Count(system->PollEvents(), *window, WindowEventType::FocusGained) == 1);
}

TEST_CASE("An empty size is rejected")
{
    const auto system = CreateHeadless();
    CHECK(system->OpenWindow(SizedDesc({0, 720})) == nullptr);
    CHECK(system->OpenWindow(SizedDesc({1280, 0})) == nullptr);
    CHECK(system->OpenWindow(SizedDesc({0x80000000u, 720})) == nullptr);
    CHECK(system->PollEvents().empty());

#if !REALITY_SHIPPING
    const auto window = Open(*system);
    const ScopedAssertRecorder asserts;
    window->SetSize({0, 0});
    CHECK(asserts.GetCount() == 1);
    CHECK(window->GetSize() == kDefaultSize);
#endif
}

TEST_CASE("Resizing reports one event per poll")
{
    const auto system = CreateHeadless();
    const auto window = Open(*system);

    window->SetSize({640, 480});
    CHECK(window->GetSize() == Extent2D{640, 480});
    auto events = system->PollEvents();
    CHECK(events.size() == 1);
    CHECK(Count(events, *window, WindowEventType::FramebufferResized) == 1);
    CHECK(system->PollEvents().empty());

    window->SetSize({640, 480});
    CHECK(system->PollEvents().empty());

    window->SetSize({700, 500});
    window->SetSize({800, 600});
    CHECK(system->PollEvents().size() == 1);

    // Back to the reported size before polling: nothing changed for the caller.
    window->SetSize({700, 500});
    window->SetSize({800, 600});
    CHECK(system->PollEvents().empty());
}

TEST_CASE("Fullscreen covers the monitor and restores the size")
{
    const auto system = CreateHeadless();
    const auto window = Open(*system, SizedDesc({800, 600}));

    window->SetMode(WindowMode::Fullscreen);
    CHECK(window->GetMode() == WindowMode::Fullscreen);
    CHECK(window->GetSize() == kMonitorSize);
    CHECK(window->GetFramebufferSize() == kMonitorSize);
    CHECK(Count(system->PollEvents(), *window, WindowEventType::FramebufferResized) == 1);

    window->SetMode(WindowMode::Fullscreen);
    CHECK(system->PollEvents().empty());

    window->SetMode(WindowMode::Windowed);
    CHECK(window->GetMode() == WindowMode::Windowed);
    CHECK(window->GetSize() == Extent2D{800, 600});
    CHECK(Count(system->PollEvents(), *window, WindowEventType::FramebufferResized) == 1);
}

TEST_CASE("SetSize in fullscreen only changes the windowed size")
{
    const auto system = CreateHeadless();
    const auto window = Open(*system);
    window->SetMode(WindowMode::Fullscreen);
    system->PollEvents();

    window->SetSize({320, 200});
    CHECK(window->GetSize() == kMonitorSize);
    CHECK(system->PollEvents().empty());

    window->SetMode(WindowMode::Windowed);
    CHECK(window->GetSize() == Extent2D{320, 200});
}

TEST_CASE("A window can open in fullscreen, even if asked to be hidden")
{
    const auto system = CreateHeadless();
    WindowDesc desc;
    desc.mode = WindowMode::Fullscreen;
    desc.visible = false;
    const auto window = system->OpenWindow(desc);
    REQUIRE(window);
    CHECK(window->GetMode() == WindowMode::Fullscreen);
    CHECK(window->GetSize() == kMonitorSize);
    CHECK(window->IsFocused());
    CHECK(Count(system->PollEvents(), *window, WindowEventType::FramebufferResized) == 0);

    window->SetMode(WindowMode::Windowed);
    CHECK(window->GetSize() == kDefaultSize);
}

TEST_CASE("A close request is reported once and leaves the window open")
{
    const auto system = CreateHeadless();
    const auto window = Open(*system);

    window->RequestClose();
    const auto events = system->PollEvents();
    CHECK(events.size() == 1);
    CHECK(Count(events, *window, WindowEventType::CloseRequested) == 1);
    CHECK(window->GetSize() == kDefaultSize);
    CHECK(system->PollEvents().empty());
}

TEST_CASE("Events of two windows are told apart, in order of arrival")
{
    const auto system = CreateHeadless();
    const auto first = Open(*system);
    const auto second = system->OpenWindow(WindowDesc{});
    REQUIRE(second);
    CHECK(first->GetId() != second->GetId());

    first->RequestClose();
    const auto events = system->PollEvents();
    REQUIRE(events.size() == 3);
    CHECK(events[0] == WindowEvent{first->GetId(), WindowEventType::FocusLost});
    CHECK(events[1] == WindowEvent{second->GetId(), WindowEventType::FocusGained});
    CHECK(events[2] == WindowEvent{first->GetId(), WindowEventType::CloseRequested});
}

TEST_CASE("Destroying a window discards its pending events")
{
    const auto system = CreateHeadless();
    const auto first = Open(*system);
    auto second = Open(*system);
    const WindowId secondId = second->GetId();

    first->RequestClose();
    second->RequestClose();
    second.reset();

    const auto events = system->PollEvents();
    CHECK(events.size() == 1);
    CHECK(std::ranges::none_of(events, [secondId](const WindowEvent& e) { return e.window == secondId; }));
}

TEST_CASE("Windows can be opened and destroyed while iterating over the events")
{
    const auto system = CreateHeadless();
    auto first = Open(*system);
    auto second = Open(*system);
    first->RequestClose();
    second->RequestClose();
    const WindowId firstId = first->GetId();
    const WindowId secondId = second->GetId();

    std::unique_ptr<Window> opened;
    std::size_t visited = 0;
    for (const WindowEvent& event : system->PollEvents())
    {
        CHECK(event.window == (visited == 0 ? firstId : secondId));
        ++visited;
        first.reset();
        second.reset();
        opened = system->OpenWindow(WindowDesc{});
        REQUIRE(opened);
        opened->RequestClose();
    }
    CHECK(visited == 2);
    // Identifiers are not reused.
    CHECK(opened->GetId() != firstId);
    CHECK(opened->GetId() != secondId);
    CHECK(Count(system->PollEvents(), *opened, WindowEventType::CloseRequested) == 1);
}

TEST_CASE("Identifiers are not reused by a new window system")
{
    auto system = CreateHeadless();
    auto window = Open(*system);
    const WindowId previous = window->GetId();
    window.reset();
    system.reset();

    system = CreateHeadless();
    window = Open(*system);
    CHECK(window->GetId() != previous);
}

#if !REALITY_SHIPPING
TEST_CASE("A window that outlives its system is asserted and can still be destroyed")
{
    auto system = CreateHeadless();
    auto window = Open(*system);
    const ScopedAssertRecorder asserts;
    system.reset();
    CHECK(asserts.GetCount() == 1);
    window.reset();
    CHECK(CreateHeadless() != nullptr);
}

TEST_CASE("Using the window system from another thread is asserted")
{
    const auto system = CreateHeadless();
    const ScopedAssertRecorder asserts;
    std::thread([&system] { system->PollEvents(); }).join();
    CHECK(asserts.GetCount() >= 1);
}
#endif
