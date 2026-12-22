#include "Platform/Glfw/GlfwCursor.h"

#include "Platform/Glfw/WindowImpl.h"
#include "Platform/Glfw/WindowSystemImpl.h"
#include "RhiLogCategories.h"

#include <RealityCore/Log/Log.h>

#include <GLFW/glfw3.h>

namespace reality::rhi
{

namespace
{

using core::CursorShape;

int ToGlfwShape(CursorShape shape) noexcept
{
    switch (shape)
    {
    case CursorShape::Text: return GLFW_IBEAM_CURSOR;
    case CursorShape::Hand: return GLFW_POINTING_HAND_CURSOR;
    case CursorShape::ResizeAll: return GLFW_RESIZE_ALL_CURSOR;
    case CursorShape::ResizeHorizontal: return GLFW_RESIZE_EW_CURSOR;
    case CursorShape::ResizeVertical: return GLFW_RESIZE_NS_CURSOR;
    case CursorShape::ResizeDiagonalUp: return GLFW_RESIZE_NESW_CURSOR;
    case CursorShape::ResizeDiagonalDown: return GLFW_RESIZE_NWSE_CURSOR;
    case CursorShape::NotAllowed: return GLFW_NOT_ALLOWED_CURSOR;
    case CursorShape::Arrow:
    case CursorShape::Count: break;
    }
    return GLFW_ARROW_CURSOR;
}

} // namespace

GlfwCursor::GlfwCursor(const WindowSystem::Impl& owner) noexcept
    : m_owner(owner)
    , m_create(&glfwCreateStandardCursor)
{
}

void GlfwCursor::SetShape(CursorShape shape)
{
    m_owner.AssertOwnerThread();
    if (shape >= CursorShape::Count)
    {
        shape = CursorShape::Arrow;
    }
    if (shape == m_shape)
    {
        return;
    }
    m_shape = shape;

    // Without a cursor, GLFW shows the arrow.
    GLFWcursor* const cursor = shape == CursorShape::Arrow ? nullptr : FindOrCreate(shape);
    if (cursor == m_shown)
    {
        return;
    }
    m_shown = cursor;
    for (Window::Impl* window : m_owner.GetWindows())
    {
        // Null while the window is being opened.
        if (window->handle != nullptr)
        {
            glfwSetCursor(window->handle, cursor);
        }
    }
}

void GlfwCursor::OnWindowOpened(Window::Impl& window) noexcept
{
    glfwSetCursor(window.handle, m_shown);
}

GLFWcursor* GlfwCursor::FindOrCreate(CursorShape shape)
{
    const auto index = static_cast<std::size_t>(shape);
    if (m_isCreated[index])
    {
        return m_cursors[index];
    }
    m_isCreated[index] = true;

    // That the system does not have a shape is an error for GLFW, but not here: the callback that logs errors is not
    // called and only the others are logged.
    const GLFWerrorfun logError = glfwSetErrorCallback(nullptr);
    glfwGetError(nullptr); // Forgets a previous one.
    m_cursors[index] = m_create(ToGlfwShape(shape));
    const char* description = nullptr;
    const int error = glfwGetError(&description);
    glfwSetErrorCallback(logError);
    if (m_cursors[index] == nullptr && error != GLFW_NO_ERROR && error != GLFW_CURSOR_UNAVAILABLE)
    {
        REALITY_LOG(LogRHI, Error, "A cursor could not be created. GLFW error {:#x}: {}", error,
                    description != nullptr ? description : "");
    }
    return m_cursors[index];
}

} // namespace reality::rhi
