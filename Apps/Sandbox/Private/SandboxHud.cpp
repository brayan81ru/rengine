#include "SandboxHud.h"

#include <RealityCore/Assets/AssetLoader.h>
#include <RealityCore/CVar/CVar.h>
#include <RealityRenderer/UI/TextLayout.h>

#include <algorithm>
#include <cmath>

namespace reality::sandbox
{

namespace
{

core::CVar<bool> CVarHud("sys.Sandbox.Hud", true, "Whether the text and sprite of the demo are shown.");
core::CVar<float> CVarHudSize("sys.Sandbox.Hud.Size", 24.0f, "Size of the text of the demo, pixels, [8, 200].");

constexpr float kMargin = 16.0f;
constexpr float kTurnSpeed = 1.0f; // Radians per second.
constexpr float kTurn = 6.28318530718f;

} // namespace

SandboxHud::SandboxHud(core::AssetLoader& loader)
    : m_font(loader.Load<core::FontView>(core::AssetId::FromPath("Fonts/DroidSansMono.rfont")))
{
}

const renderer::UiProxy& SandboxHud::Build(rhi::Extent2D extent, float seconds)
{
    m_ui.Clear();
    m_angle = std::fmod(m_angle + seconds * kTurnSpeed, kTurn);
    const core::FontView* const font = m_font.Get();
    if (!CVarHud.Get() || font == nullptr || extent.IsEmpty())
    {
        return m_ui;
    }
    const float size = std::clamp(CVarHudSize.Get(), 8.0f, 200.0f);
    const float bottom = static_cast<float>(extent.height) - kMargin;
    const float spriteSide = size * 2.0f;

    m_ui.quads.push_back({.rect = {{kMargin, bottom - spriteSide}, {spriteSide, spriteSide}},
                          .texture = core::AssetId::FromPath("Props/Checker.dds"),
                          .rotation = m_angle});

    const float textLeft = kMargin * 2.0f + spriteSide;
    renderer::TextStyle title;
    title.size = size;
    renderer::TextLayout::Append(*font, "Reality Engine Sandbox", {textLeft, bottom - size * 2.1f}, title, m_ui);
    renderer::TextStyle hint;
    hint.size = size * 0.75f;
    hint.color = {1.0f, 0.6f, 0.1f, 1.0f};
    renderer::TextLayout::Append(*font, "N: night/day   F: flashlight   arrows: Sun   F2: views   O: outline   F3: statistics   "
                                 "key above Tab: console",
                                 {textLeft, bottom - size * 0.9f}, hint, m_ui);
    return m_ui;
}

} // namespace reality::sandbox
