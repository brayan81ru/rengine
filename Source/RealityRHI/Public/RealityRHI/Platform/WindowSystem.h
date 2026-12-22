#pragma once

#include <RealityRHI/Platform/WindowEvent.h>
#include <RealityRHI/Platform/WindowPlatform.h>

#include <memory>
#include <span>

namespace reality::core
{
class IClipboard;
class ICursor;
class IInputSource;
}

namespace reality::rhi
{

class Window;
struct WindowDesc;

// Connection to the window system of the operating system: opens windows and pumps their events.
//
// Ownership: the application owns it and passes it by reference. At most one may exist at a time,
// because the underlying library is global to the process; another may be created afterwards.
// Lifetime: must outlive its windows (asserted) and the Vulkan instance created for them.
// Threads: main thread only, destructor included. It is the thread that runs main(), as macOS
// requires, and also the Game Thread.
class WindowSystem
{
public:
    // Defined in a private header, for the rest of RealityRHI.
    struct Impl;

    // nullptr, with the reason logged, if the platform is not available: for example, Native on a
    // machine without a display. It never falls back to another platform.
    static std::unique_ptr<WindowSystem> Create(WindowPlatform platform = WindowPlatform::Native);

    // Only RealityRHI can call it. Use Create.
    explicit WindowSystem(std::unique_ptr<Impl> impl) noexcept;
    ~WindowSystem();

    WindowSystem(const WindowSystem&) = delete;
    WindowSystem& operator=(const WindowSystem&) = delete;

    WindowPlatform GetPlatform() const noexcept;

    // nullptr, with the reason logged, if the window cannot be created.
    // Not called CreateWindow because <windows.h> defines a macro with that name.
    std::unique_ptr<Window> OpenWindow(const WindowDesc& desc);

    // Processes what the system has queued and returns the events of every window since the previous
    // call, in order of arrival. Call it once per frame. The span is valid until the next call.
    //
    // Windows may be opened, changed and destroyed while iterating over the result. It may then
    // still contain events of a destroyed window: ignore unknown identifiers.
    //
    // On some platforms it does not return while the user drags or resizes a window, so other
    // threads must not depend on the main thread making progress.
    std::span<const WindowEvent> PollEvents();

    // Keyboard and mouse of every window, and the gamepads of the machine, for a core::InputSystem.
    // PollEvents is what feeds it, connections of gamepads included: call it before
    // InputSystem::Update. Owned by this object, which must outlive the InputSystem. Headless never
    // reports gamepads.
    core::IInputSource& GetInputSource() noexcept;

    // Owned by this object. Headless has one of its own, which other applications do not see.
    core::IClipboard& GetClipboard() noexcept;

    // Owned by this object. For all of its windows, also those opened later. Headless accepts it without effect.
    core::ICursor& GetCursor() noexcept;

    Impl& GetImpl() noexcept { return *m_impl; }

private:
    std::unique_ptr<Impl> m_impl;
};

} // namespace reality::rhi
