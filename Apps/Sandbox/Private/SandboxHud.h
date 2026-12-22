#pragma once

#include <RealityCore/Assets/AssetHandle.h>
#include <RealityCore/Assets/FontView.h>
#include <RealityRHI/Platform/Extent2D.h>
#include <RealityRenderer/UI/UiProxy.h>

namespace reality::core
{
class AssetLoader;
}

namespace reality::sandbox
{

// The 2D of the game over the scene, with sprites and MSDF text and without Dear ImGui: a title, the main controls and
// a sprite that turns.
//
// CVars, read by every Build:
// - sys.Sandbox.Hud: whether it is shown.
// - sys.Sandbox.Hud.Size: pixels of the text, [8, 200].
//
// Lifetime: the AssetLoader must outlive it.
// Threads: the Game Thread.
class SandboxHud
{
public:
    explicit SandboxHud(core::AssetLoader& loader);

    // extent: of the image, in pixels. seconds: of the frame. The result is valid until the next call.
    const renderer::UiProxy& Build(rhi::Extent2D extent, float seconds);

private:
    core::AssetHandle<core::FontView> m_font;
    renderer::UiProxy m_ui;
    float m_angle = 0.0f;
};

} // namespace reality::sandbox
