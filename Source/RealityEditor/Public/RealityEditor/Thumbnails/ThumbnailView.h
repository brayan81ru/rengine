#pragma once

#include <RealityRenderer/ImGui/ImGuiTextureId.h>

namespace reality::editor
{

// How to draw the thumbnail of an asset in this frame. See AssetThumbnails::Get.
struct ThumbnailView
{
    renderer::ImGuiTextureId m_image = renderer::ImGuiTextureId::Invalid; // Invalid: the icon of the type.
    float m_aspect = 1.0f; // Width / height. The image is fitted in the tile, without cutting it.
    bool m_isStale = false; // Of the asset before its last change: the new one is on its way.
};

} // namespace reality::editor
