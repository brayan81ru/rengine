#pragma once

#include <RealityRHI/Platform/Window.h>
#include <RealityRHI/Platform/WindowSystem.h>

#include <RealityCore/Input/ICursor.h>

#include <array>
#include <cstddef>

struct GLFWcursor;

namespace reality::rhi
{

// The standard cursors of GLFW, for every window of a WindowSystem. Each one is created the first time it is asked for,
// and only once, also if the system does not have it. GLFW keeps the cursor of a window through the changes of cursor
// mode, so capturing and releasing need nothing.
//
// Ownership: a member of WindowSystem::Impl. glfwTerminate destroys the cursors, and it is destroyed afterwards, so its
// destructor must not call GLFW. Threads: main thread only (asserted).
class GlfwCursor final : public core::ICursor
{
public:
    // The signature of glfwCreateStandardCursor.
    using CreateFunction = GLFWcursor* (*)(int glfwShape);

    explicit GlfwCursor(const WindowSystem::Impl& owner) noexcept;

    GlfwCursor(const GlfwCursor&) = delete;
    GlfwCursor& operator=(const GlfwCursor&) = delete;

    void SetShape(core::CursorShape shape) override;

    // The native window exists. Gives it the current cursor.
    void OnWindowOpened(Window::Impl& window) noexcept;

    // What the windows have. nullptr is the arrow of the system.
    GLFWcursor* GetShownCursor() const noexcept { return m_shown; }

    // For tests, before the first SetShape: a system that does not have some shape.
    void SetCreateFunction(CreateFunction create) noexcept { m_create = create; }

private:
    static constexpr auto kShapeCount = static_cast<std::size_t>(core::CursorShape::Count);

    // nullptr if the system does not have it.
    GLFWcursor* FindOrCreate(core::CursorShape shape);

    const WindowSystem::Impl& m_owner;
    CreateFunction m_create;
    std::array<GLFWcursor*, kShapeCount> m_cursors{};
    std::array<bool, kShapeCount> m_isCreated{}; // Tried, with or without success.
    core::CursorShape m_shape = core::CursorShape::Arrow;
    GLFWcursor* m_shown = nullptr;
};

} // namespace reality::rhi
