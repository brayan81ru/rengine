#pragma once

#include <cstdint>

namespace reality::renderer
{

// What SceneRenderer shows instead of the final image. Value of the CVar r.Debug.View: do not reorder.
//
// Data is shown so that a channel of value x gives the output code round(255 * x), that is, without the curve of
// sRGB; only colors have it. Pixels without geometry are black.
enum class SceneDebugView : std::int32_t
{
    None = 0,     // The final image.
    BaseColor = 1, // As a color.
    Normal = 2,    // World space: normal * 0.5 + 0.5.
    Roughness = 3, // Perceptual, as in the material.
    Metallic = 4,
    Reflectance = 5,
    Occlusion = 6,
    Emissive = 7, // As a color, with the exposure, clamped to 1.
    Depth = 8,    // Of the depth buffer: 1 at the near plane, 0 at infinity.
    // Of the shadow of the Sun, over the base color. See ShadowDebugPass, in this module.
    ShadowCascades = 9,    // A color for each cascade, mixed where the image mixes them. Grey: without shadows.
    ShadowTexels = 10,     // A chessboard with the texels of the maps. It must stay fixed to the world.
    ShadowPenumbra = 11,   // Its radius in texels: black where MinRadius limits it, white where MaxRadius does.
    ShadowVisibility = 12, // How much of the Sun is seen: 0 none, 1 all.
    // Of the shadows of the point and spot lights. See LocalShadowDebugPass, in this module. The first three show, in each pixel,
    // the light with a shadow that gives it the most light.
    LocalShadowTexels = 13,     // As ShadowTexels, with a color for each face.
    LocalShadowPenumbra = 14,   // As ShadowPenumbra.
    LocalShadowVisibility = 15, // How much of the light is seen: 0 none, 1 all.
    LocalShadowCount = 16,      // How many shadows the pixel reads: from blue, one, to red, eight or more.
    ShadowAtlas = 17,           // Its first page. Framed in green, kept; yellow, with something that moves; red, drawn now.
    // Of rays from the camera, see RayTracingDebugPass, in this module. Without ray tracing they show the final image, and it
    // is logged once.
    RayTracedBaseColor = 18, // As BaseColor: the same image, but for what MaterialRayColor cannot evaluate.
    // The distance of the ray against the depth. Red: the ray hits something nearer. Blue: farther, or nothing. Grey: the
    // same, within the error that the level of detail of raster may have. Black: neither has geometry.
    RayTracedDifference = 19,
    // Motion since the previous frame: grey is none, and each end of red (right) and green (down) is 16 pixels.
    Velocity = 20,
    Count
};

constexpr bool IsShadowView(SceneDebugView view) noexcept
{
    return view >= SceneDebugView::ShadowCascades && view <= SceneDebugView::ShadowVisibility;
}

constexpr bool IsLocalShadowView(SceneDebugView view) noexcept
{
    return view >= SceneDebugView::LocalShadowTexels && view <= SceneDebugView::ShadowAtlas;
}

constexpr bool IsRayTracingView(SceneDebugView view) noexcept
{
    return view == SceneDebugView::RayTracedBaseColor || view == SceneDebugView::RayTracedDifference;
}

} // namespace reality::renderer
