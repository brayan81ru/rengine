#include "SandboxTools.h"

#include <RealityCore/CVar/CVar.h>
#include <RealityCore/Input/IClipboard.h>
#include <RealityCore/Input/IInputSource.h>
#include <RealityEngine/ImGui/DebugText.h>
#include <RealityEngine/ImGui/ImGuiFrameDesc.h>
#include <RealityEngine/ImGui/ImGuiSession.h>
#include <RealityEngine/Stats/FrameStatsExchange.h>
#include <RealityRenderer/ImGui/ImGuiProxy.h>
#include <RealityRenderer/Scene/CameraProxy.h>

namespace reality::sandbox
{

namespace
{

core::CVar<bool> CVarConsoleOpen("sys.Sandbox.Console.Open", false, "Opens the console at the start.");
core::CVar<std::string> CVarConsoleExec("sys.Sandbox.Console.Exec", "",
                                        "Lines of the console to run after the start, separated by ';'.");

constexpr std::uint32_t kFramesPerLine = 30;

} // namespace

SandboxTools::SandboxTools(core::CVarRegistry& registry, core::IInputSource& source, core::IClipboard& clipboard)
    : m_source(source)
    , m_imgui(engine::ImGuiSession::Create(source, clipboard))
    , m_console(registry)
{
    m_consoleView.SetOpen(CVarConsoleOpen.Get());
    m_pending = CVarConsoleExec.Get();
}

SandboxTools::~SandboxTools() = default;

core::IInputSource& SandboxTools::GetInputSource() noexcept
{
    return m_imgui ? m_imgui->GetInputSource() : m_source;
}

void SandboxTools::BeginFrame(const engine::ImGuiFrameDesc& desc)
{
    if (!m_pending.empty() && ++m_frames >= kFramesPerLine)
    {
        m_frames = 0;
        const std::size_t end = m_pending.find(';');
        const std::string line = m_pending.substr(0, end);
        m_pending.erase(0, end == std::string::npos ? end : end + 1);
        m_console.Execute(line);
    }
    if (m_imgui)
    {
        m_imgui->BeginFrame(desc);
        m_consoleView.Draw();
    }
}

void SandboxTools::EndFrame(const engine::FrameStatsExchange& exchange, float seconds,
                            const renderer::CameraProxy* camera, const std::optional<SelectionLabel>& label,
                            renderer::ImGuiProxy& proxy)
{
    if (!m_imgui)
    {
        proxy.Clear();
        return;
    }
    if (camera != nullptr && label)
    {
        engine::DebugText::Draw(*camera, label->position, label->name);
    }
    exchange.Read(m_stats);
    m_overlay.Draw(m_stats, seconds);
    m_imgui->EndFrame(proxy);
}

} // namespace reality::sandbox
