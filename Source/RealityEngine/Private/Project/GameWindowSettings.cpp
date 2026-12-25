#include <RealityEngine/Project/GameWindowSettings.h>

#include <RealityCore/CVar/CVar.h>

#include <algorithm>
#include <array>
#include <cstdint>

namespace reality::engine
{
namespace
{

constexpr std::int32_t kMinSize = 64;
constexpr std::int32_t kMaxSize = 16384;

core::CVar<std::int32_t> CVarWidth("sys.Game.Window.Width", 1600, "Width of the window of the game.",
                                   core::CVarFlags::StartupOnly, {.m_min = kMinSize, .m_max = kMaxSize});
core::CVar<std::int32_t> CVarHeight("sys.Game.Window.Height", 900, "Height of the window of the game.",
                                    core::CVarFlags::StartupOnly, {.m_min = kMinSize, .m_max = kMaxSize});
core::CVar<bool> CVarFullscreen("sys.Game.Window.Fullscreen", false, "The game starts in fullscreen.",
                                core::CVarFlags::StartupOnly);
core::CVar<bool> CVarResizable("sys.Game.Window.Resizable", true, "The window of the game can be resized.",
                               core::CVarFlags::StartupOnly);

constexpr std::array<std::string_view, 4> kNames{"sys.Game.Window.Width", "sys.Game.Window.Height",
                                                 "sys.Game.Window.Fullscreen", "sys.Game.Window.Resizable"};

std::uint32_t Clamp(std::int32_t size) noexcept
{
    return static_cast<std::uint32_t>(std::clamp(size, kMinSize, kMaxSize));
}

} // namespace

GameWindowSettings GameWindowSettings::Read()
{
    GameWindowSettings settings;
    settings.m_size = {Clamp(CVarWidth.Get()), Clamp(CVarHeight.Get())};
    settings.m_mode = CVarFullscreen.Get() ? rhi::WindowMode::Fullscreen : rhi::WindowMode::Windowed;
    settings.m_isResizable = CVarResizable.Get();
    return settings;
}

std::span<const std::string_view> GameWindowSettings::GetCVarNames() noexcept
{
    return kNames;
}

} // namespace reality::engine
