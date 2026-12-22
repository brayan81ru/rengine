#pragma once

#include <RealityRHI/Platform/WindowSystem.h>

#include <RealityCore/Input/IClipboard.h>

#include <string>
#include <string_view>

namespace reality::rhi
{

// The clipboard of GLFW: the one of the system, or a private one if the platform is Headless.
//
// Ownership: a member of WindowSystem::Impl. Threads: main thread only (asserted).
class GlfwClipboard final : public core::IClipboard
{
public:
    explicit GlfwClipboard(const WindowSystem::Impl& owner) noexcept;

    GlfwClipboard(const GlfwClipboard&) = delete;
    GlfwClipboard& operator=(const GlfwClipboard&) = delete;

    std::string GetText() override;
    void SetText(std::string_view text) override;

private:
    const WindowSystem::Impl& m_owner;
};

} // namespace reality::rhi
