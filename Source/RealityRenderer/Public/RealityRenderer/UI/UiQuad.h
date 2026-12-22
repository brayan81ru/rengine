#pragma once

#include <RealityCore/Formats/AssetId.h>
#include <RealityCore/Math/Glm.h>
#include <RealityRenderer/UI/UiFilter.h>
#include <RealityRenderer/UI/UiQuadKind.h>
#include <RealityRenderer/UI/UiRect.h>

namespace reality::renderer
{

// A sprite, or a character of a text: all that is drawn in 2D. Without lighting nor tone mapping. See UiProxy.
//
// Text is made by TextLayout. A sprite is filled by hand:
//
//   ui.quads.push_back({.rect = {{16.0f, 16.0f}, {64.0f, 64.0f}}, .texture = AssetId::FromPath("UI/Icon.dds")});
struct UiQuad
{
    UiRect rect{};
    UiRect uv{glm::vec2(0.0f), glm::vec2(1.0f)}; // A part of the texture.
    UiRect clip = UiRect::Everything(); // Nothing is drawn outside. The rotation does not turn it.

    // Linear, and opacity, not premultiplied. Multiplies the texture, whose opacity is not premultiplied either.
    glm::vec4 color{1.0f};

    // 2D. Zero: none, which for a sprite is white, that is, a rectangle of a plain color.
    core::AssetId texture{};

    float rotation = 0.0f; // Radians around the center of rect, clockwise on the screen.

    // Text only: FontInfo::m_distanceRange in pixels of the screen, at the size of this text.
    float distanceRange = 0.0f;

    UiQuadKind kind = UiQuadKind::Sprite;
    UiFilter filter = UiFilter::Linear; // Sprites only.
};

} // namespace reality::renderer
