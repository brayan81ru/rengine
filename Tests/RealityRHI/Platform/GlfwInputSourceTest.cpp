// The headless platform produces focus changes, but no keyboard or mouse: those are simulated by
// calling the callbacks installed on the window.
#include "Platform/Glfw/GlfwInputSource.h"
#include "Platform/Glfw/WindowImpl.h"
#include "Platform/Glfw/WindowSystemImpl.h"

#include <RealityRHI/Platform/WindowDesc.h>

#include <RealityCore/CVar/CVarRegistry.h>
#include <RealityCore/Input/InputSystem.h>

#include <GLFW/glfw3.h>

#include <doctest/doctest.h>

#include <initializer_list>
#include <memory>
#include <vector>

using namespace reality::core;
using namespace reality::rhi;

namespace
{

struct Headless
{
    Headless()
    {
        REQUIRE(system);
    }

    // Built from the private type to reach the native handle.
    std::unique_ptr<Window::Impl> Open(const WindowDesc& desc = {})
    {
        auto window = std::make_unique<Window::Impl>(system->GetImpl());
        REQUIRE(window->Open(desc));
        return window;
    }

    GlfwInputSource& Source() { return system->GetImpl().GetInputSource(); }

    std::vector<InputEventType> TakeTypes()
    {
        std::vector<InputEventType> types;
        for (const InputEvent& event : Source().TakeEvents())
        {
            types.push_back(event.type);
        }
        return types;
    }

    std::unique_ptr<WindowSystem> system = WindowSystem::Create(WindowPlatform::Headless);
};

std::vector<InputEventType> Types(std::initializer_list<InputEventType> types)
{
    return types;
}

// The callback installed on the window, without removing it.
template <typename Callback>
Callback Installed(Callback (*set)(GLFWwindow*, Callback), GLFWwindow* window)
{
    const Callback callback = set(window, nullptr);
    set(window, callback);
    REQUIRE(callback != nullptr);
    return callback;
}

constexpr auto kGained = InputEventType::FocusGained;
constexpr auto kLost = InputEventType::FocusLost;
constexpr auto kWarped = InputEventType::MouseWarped;

} // namespace

TEST_CASE("The source of the window system is the one behind the public interface")
{
    Headless h;
    CHECK(&h.system->GetInputSource() == &h.Source());
}

TEST_CASE("Nothing is queued before the first TakeEvents, which reports the focus")
{
    Headless h;
    const auto window = h.Open();
    h.Source().OnKey(GLFW_KEY_W, GLFW_PRESS);
    CHECK(h.TakeTypes() == Types({kGained, kWarped}));
    CHECK(h.TakeTypes().empty());
}

TEST_CASE("Without focus the first TakeEvents reports nothing")
{
    Headless h;
    WindowDesc desc;
    desc.visible = false;
    const auto window = h.Open(desc);
    CHECK(h.TakeTypes().empty());
    glfwShowWindow(window->handle);
    CHECK(h.TakeTypes() == Types({kGained, kWarped}));
}

TEST_CASE("The focus moves between windows and is lost when the focused one closes")
{
    Headless h;
    const auto first = h.Open();
    CHECK(h.TakeTypes() == Types({kGained, kWarped}));
    auto second = h.Open();
    CHECK(h.TakeTypes() == Types({kLost, kGained, kWarped}));

    // Closing a window without the focus says nothing.
    auto third = h.Open();
    h.TakeTypes();
    second->Close();
    CHECK(h.TakeTypes().empty());
    third->Close();
    CHECK(h.TakeTypes() == Types({kLost}));
}

TEST_CASE("A gain while another window has the focus queues its loss first")
{
    Headless h;
    const auto first = h.Open();
    const auto second = h.Open();
    h.TakeTypes();

    h.Source().OnFocus(*first, true);
    CHECK(h.TakeTypes() == Types({kLost, kGained, kWarped}));
    h.Source().OnFocus(*first, true);
    h.Source().OnFocus(*second, false);
    CHECK(h.TakeTypes().empty());
}

TEST_CASE("The callbacks of a window report keyboard and mouse")
{
    Headless h;
    const auto window = h.Open();
    InputSystem input(h.system->GetInputSource());
    input.Update();
    GLFWwindow* const handle = window->handle;

    const auto key = Installed(&glfwSetKeyCallback, handle);
    key(handle, GLFW_KEY_W, 0, GLFW_PRESS, 0);
    key(handle, GLFW_KEY_W, 0, GLFW_REPEAT, 0);
    key(handle, GLFW_KEY_UNKNOWN, 0, GLFW_PRESS, 0);
    Installed(&glfwSetCharCallback, handle)(handle, U'w');
    Installed(&glfwSetMouseButtonCallback, handle)(handle, GLFW_MOUSE_BUTTON_RIGHT, GLFW_PRESS, 0);
    Installed(&glfwSetCursorPosCallback, handle)(handle, 10.0, 20.0);
    Installed(&glfwSetScrollCallback, handle)(handle, 0.0, -1.0);

    input.Update();
    CHECK(input.HasFocus());
    CHECK(input.IsKeyDown(Key::W));
    CHECK(input.GetText() == std::u32string_view(U"w"));
    CHECK(input.IsMouseButtonDown(MouseButton::Right));
    CHECK(input.GetMousePosition() == glm::vec2(10.0f, 20.0f));
    CHECK(input.GetScrollDelta() == glm::vec2(0.0f, -1.0f));

    key(handle, GLFW_KEY_W, 0, GLFW_RELEASE, 0);
    input.Update();
    CHECK(input.WasKeyReleased(Key::W));

    for (std::size_t slot = 0; slot < InputSystem::kMaxGamepads; ++slot)
    {
        CHECK_FALSE(input.IsGamepadConnected(slot));
    }
}

TEST_CASE("Movement over a window without the focus is ignored")
{
    Headless h;
    const auto first = h.Open();
    const auto second = h.Open();
    h.TakeTypes();
    h.Source().OnMouseMove(*first, 1.0, 2.0);
    CHECK(h.TakeTypes().empty());
    h.Source().OnMouseMove(*second, 1.0, 2.0);
    CHECK(h.TakeTypes() == Types({InputEventType::MouseMoved}));
}

TEST_CASE("The cursor mode applies to every window and warps when capturing changes")
{
    Headless h;
    const auto first = h.Open();
    h.TakeTypes();
    const auto mode = [](const Window::Impl& window)
    { return glfwGetInputMode(window.handle, GLFW_CURSOR); };

    h.Source().SetCursorMode(CursorMode::Hidden);
    CHECK(mode(*first) == GLFW_CURSOR_HIDDEN);
    CHECK(h.TakeTypes().empty());

    h.Source().SetCursorMode(CursorMode::Captured);
    CHECK(mode(*first) == GLFW_CURSOR_DISABLED);
    CHECK(h.TakeTypes() == Types({kWarped}));
    h.Source().SetCursorMode(CursorMode::Captured);
    CHECK(h.TakeTypes().empty());

    const auto second = h.Open();
    CHECK(mode(*second) == GLFW_CURSOR_DISABLED);
    h.TakeTypes();

    h.Source().SetCursorMode(CursorMode::Normal);
    CHECK(mode(*first) == GLFW_CURSOR_NORMAL);
    CHECK(mode(*second) == GLFW_CURSOR_NORMAL);
    CHECK(h.TakeTypes() == Types({kWarped}));
}

TEST_CASE("Raw mouse motion follows its CVar")
{
    Headless h;
    const auto window = h.Open();
    const auto isRaw = [&window]
    { return glfwGetInputMode(window->handle, GLFW_RAW_MOUSE_MOTION) == GLFW_TRUE; };
    CHECK(isRaw());

    CVarRegistry& registry = CVarRegistry::Get();
    registry.Set("sys.Input.Mouse.RawMotion", false, CVarLayer::Runtime);
    h.TakeTypes();
    CHECK_FALSE(isRaw());
    const auto second = h.Open();
    CHECK(glfwGetInputMode(second->handle, GLFW_RAW_MOUSE_MOTION) == GLFW_FALSE);

    registry.Clear("sys.Input.Mouse.RawMotion", CVarLayer::Runtime);
    h.TakeTypes();
    CHECK(isRaw());
}
