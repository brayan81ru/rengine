#include "SandboxLayout.h"

#include <RealityCore/CVar/CVar.h>

#include <algorithm>

namespace reality::sandbox
{

namespace
{

core::CVar<float> CVarImageSize("sys.Sandbox.Image.Size", 0.5f,
                                "Side of the large image, as a fraction of the shorter side of the window.");
core::CVar<float> CVarThumbnailSize("sys.Sandbox.Thumbnail.Size", 96.0f,
                                    "Side of each thumbnail, in screen coordinates.");
core::CVar<float> CVarThumbnailMargin("sys.Sandbox.Thumbnail.Margin", 12.0f,
                                      "Space around the thumbnails, in screen coordinates.");

} // namespace

SandboxLayout::SandboxLayout(rhi::Extent2D windowSize, std::uint32_t textureCount, const SandboxState& state)
{
    const glm::vec2 window(static_cast<float>(windowSize.width), static_cast<float>(windowSize.height));
    const float side = std::max(CVarImageSize.Get(), 0.0f) * std::min(window.x, window.y) * state.imageScale;
    m_image.size = glm::vec2(side);
    m_image.position = window * (glm::vec2(0.5f) + state.imageOffset) - m_image.size * 0.5f;

    if (textureCount == 0)
    {
        return;
    }
    const float count = static_cast<float>(textureCount);
    const float margin =
        std::clamp(CVarThumbnailMargin.Get(), 0.0f, window.x / (2.0f * (count + 1.0f)));
    const float thumbnail =
        std::clamp(CVarThumbnailSize.Get(), 0.0f, (window.x - margin * (count + 1.0f)) / count);
    const float rowWidth = thumbnail * count + margin * (count - 1.0f);
    const float left = (window.x - rowWidth) * 0.5f;
    for (std::uint32_t i = 0; i < textureCount; ++i)
    {
        m_thumbnails.push_back({{left + static_cast<float>(i) * (thumbnail + margin), window.y - margin - thumbnail},
                                {thumbnail, thumbnail}});
    }
}

std::optional<std::uint32_t> SandboxLayout::FindThumbnail(glm::vec2 point) const noexcept
{
    for (std::size_t i = 0; i < m_thumbnails.size(); ++i)
    {
        if (m_thumbnails[i].Contains(point))
        {
            return static_cast<std::uint32_t>(i);
        }
    }
    return std::nullopt;
}

} // namespace reality::sandbox
