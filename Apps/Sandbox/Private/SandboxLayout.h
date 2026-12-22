#pragma once

#include "SandboxState.h"
#include "ScreenRect.h"

#include <RealityRHI/Platform/Extent2D.h>

#include <cstdint>
#include <optional>
#include <vector>

namespace reality::sandbox
{

// Where everything is drawn in a window, for drawing it and for the mouse.
//
// CVars, fractions and screen coordinates:
// - sys.Sandbox.Image.Size: side of the large image at scale 1, as a fraction of the shorter side.
// - sys.Sandbox.Thumbnail.Size and .Margin: in screen coordinates. They shrink if the row does not fit.
class SandboxLayout
{
public:
    SandboxLayout(rhi::Extent2D windowSize, std::uint32_t textureCount, const SandboxState& state);

    const ScreenRect& GetImage() const noexcept { return m_image; }

    // One for each texture, in a row at the bottom.
    const std::vector<ScreenRect>& GetThumbnails() const noexcept { return m_thumbnails; }

    std::optional<std::uint32_t> FindThumbnail(glm::vec2 point) const noexcept;

private:
    ScreenRect m_image;
    std::vector<ScreenRect> m_thumbnails;
};

} // namespace reality::sandbox
