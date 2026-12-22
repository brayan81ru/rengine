#include "Platform/Glfw/GlfwClipboard.h"

#include "Platform/Glfw/WindowSystemImpl.h"
#include "RhiLogCategories.h"

#include <RealityCore/Log/Log.h>

#include <GLFW/glfw3.h>

namespace reality::rhi
{

GlfwClipboard::GlfwClipboard(const WindowSystem::Impl& owner) noexcept
    : m_owner(owner)
{
}

std::string GlfwClipboard::GetText()
{
    m_owner.AssertOwnerThread();
    // For GLFW it is an error that the clipboard is empty or has something else, such as an image. It is not for the
    // caller, so the callback that logs errors is not called and only the others are logged.
    const GLFWerrorfun logError = glfwSetErrorCallback(nullptr);
    glfwGetError(nullptr); // Forgets a previous one.
    const char* const text = glfwGetClipboardString(nullptr); // Of GLFW, until the next call.
    const char* description = nullptr;
    const int error = glfwGetError(&description);
    glfwSetErrorCallback(logError);
    if (text != nullptr)
    {
        return text;
    }
    if (error != GLFW_NO_ERROR && error != GLFW_FORMAT_UNAVAILABLE)
    {
        REALITY_LOG(LogRHI, Error, "The clipboard could not be read. GLFW error {:#x}: {}", error,
                    description != nullptr ? description : "");
    }
    return {};
}

void GlfwClipboard::SetText(std::string_view text)
{
    m_owner.AssertOwnerThread();
    // GLFW needs the null character at the end. It logs its errors through its callback.
    glfwSetClipboardString(nullptr, std::string(text).c_str());
}

} // namespace reality::rhi
