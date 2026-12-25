#pragma once

#include <RealityEditor/Preview/PreviewShape.h>
#include <RealityRenderer/Renderer/SceneDebugView.h>

#include <cstdint>
#include <optional>

namespace reality::editor
{

// What the user changes of a preview. Of each document, and not saved with the asset.
//
// The light, the sky and the exposure with which it starts are CVars, so that a project may have its own stage:
// sys.Editor.Preview.Sky (asset path; "Engine/Sky/DefaultSky.dds", that of the engine; without it, a sky of a single
// color), .SkyIntensity,
// .SunIlluminance and .Ev100.
struct PreviewSettings
{
    PreviewShape m_shape = PreviewShape::Sphere; // Only of a material.
    float m_lightYaw = -30.0f; // Degrees, of the Sun and of the sky together.
    float m_lightPitch = -45.0f;
    float m_exposureStops = 0.0f; // Over sys.Editor.Preview.Ev100: positive is brighter.
    bool m_isSunVisible = true;
    bool m_isGroundVisible = true;
    std::optional<std::int32_t> m_forcedLod{}; // Only of a mesh. Empty: the one of the distance, as in the game.
    std::optional<renderer::SceneDebugView> m_debugView{}; // Only of a mesh. Empty: r.Debug.View.

    friend bool operator==(const PreviewSettings&, const PreviewSettings&) = default;
};

} // namespace reality::editor
