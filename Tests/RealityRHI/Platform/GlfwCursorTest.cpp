// The headless platform has every shape and shows none: what the windows were given is read from the private type.
#include "../../RealityCore/MemoryLogSink.h"
#include "../../RealityCore/ScopedLogSink.h"

#include "Platform/Glfw/GlfwCursor.h"
#include "Platform/Glfw/WindowSystemImpl.h"

#include <RealityRHI/Platform/Window.h>
#include <RealityRHI/Platform/WindowDesc.h>

#include <RealityCore/Input/IInputSource.h>

#include <GLFW/glfw3.h>

#include <doctest/doctest.h>

#include <memory>

using namespace reality;
using core::CursorShape;

namespace
{

struct Headless
{
    Headless()
    {
        REQUIRE(system);
        window = system->OpenWindow(rhi::WindowDesc{});
        REQUIRE(window);
    }

    rhi::GlfwCursor& Cursor() { return system->GetImpl().GetCursor(); }

    std::unique_ptr<rhi::WindowSystem> system = rhi::WindowSystem::Create(rhi::WindowPlatform::Headless);
    std::unique_ptr<rhi::Window> window;
};

int g_creations = 0;

// A system without diagonal cursors, as GLFW reports it.
GLFWcursor* CreateWithoutDiagonals(int shape)
{
    ++g_creations;
    if (shape == GLFW_RESIZE_NESW_CURSOR || shape == GLFW_RESIZE_NWSE_CURSOR)
    {
        return nullptr;
    }
    return glfwCreateStandardCursor(shape);
}

} // namespace

TEST_CASE("Cursor: headless accepts every shape, without logging an error")
{
    Headless h;
    const auto log = std::make_shared<MemoryLogSink>();
    const ScopedLogSink scopedLog(log);
    core::ICursor& cursor = h.system->GetCursor();
    CHECK(&cursor == &h.Cursor());
    for (int value = 0; value < static_cast<int>(CursorShape::Count); ++value)
    {
        cursor.SetShape(static_cast<CursorShape>(value));
        CHECK((h.Cursor().GetShownCursor() == nullptr) == (value == static_cast<int>(CursorShape::Arrow)));
    }
    CHECK(log->m_entries.empty());
}

TEST_CASE("Cursor: a shape that the system does not have is an arrow, and is asked for only once")
{
    Headless h;
    g_creations = 0;
    h.Cursor().SetCreateFunction(&CreateWithoutDiagonals);

    h.Cursor().SetShape(CursorShape::Hand);
    CHECK(h.Cursor().GetShownCursor() != nullptr);
    h.Cursor().SetShape(CursorShape::ResizeDiagonalUp);
    CHECK(h.Cursor().GetShownCursor() == nullptr);
    h.Cursor().SetShape(CursorShape::Hand);
    h.Cursor().SetShape(CursorShape::ResizeDiagonalUp);
    CHECK(h.Cursor().GetShownCursor() == nullptr);
    CHECK(g_creations == 2);

    // A value out of the enum, as a script could send.
    h.Cursor().SetShape(CursorShape::Hand);
    h.Cursor().SetShape(static_cast<CursorShape>(200));
    CHECK(h.Cursor().GetShownCursor() == nullptr);
    CHECK(g_creations == 2);
}

TEST_CASE("Cursor: the shape is kept after capturing and releasing the mouse, and by new windows")
{
    Headless h;
    h.system->GetCursor().SetShape(CursorShape::Text);
    GLFWcursor* const text = h.Cursor().GetShownCursor();
    REQUIRE(text != nullptr);

    core::IInputSource& input = h.system->GetInputSource();
    input.SetCursorMode(core::CursorMode::Captured);
    CHECK(h.Cursor().GetShownCursor() == text);
    input.SetCursorMode(core::CursorMode::Normal);
    CHECK(h.Cursor().GetShownCursor() == text);

    const auto second = h.system->OpenWindow(rhi::WindowDesc{});
    REQUIRE(second);
    h.window.reset();
    h.system->GetCursor().SetShape(CursorShape::Hand);
    CHECK(h.Cursor().GetShownCursor() != text);
}

TEST_CASE("Cursor: a shape chosen before the first window")
{
    const auto system = rhi::WindowSystem::Create(rhi::WindowPlatform::Headless);
    REQUIRE(system);
    system->GetCursor().SetShape(CursorShape::NotAllowed);
    const auto window = system->OpenWindow(rhi::WindowDesc{});
    REQUIRE(window);
    CHECK(system->GetImpl().GetCursor().GetShownCursor() != nullptr);
}
