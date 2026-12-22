#pragma once

#include <RealityRenderer/ImGui/ImGuiTextureId.h>

#include <cstddef>
#include <cstdint>
#include <vector>

namespace reality::renderer
{

// A texture that changes in this frame. See ImGuiProxy.
//
// With pixels, it is created, or replaced as a whole if the id already exists, which keeps its size. Without them, it
// is released. The whole texture and not only what changed: NVRHI writes whole subresources, and the atlas only changes
// in the frames that use new glyphs.
struct ImGuiTextureUpdate
{
    ImGuiTextureId id = ImGuiTextureId::Invalid;
    std::uint32_t width = 0;
    std::uint32_t height = 0;
    std::vector<std::byte> pixels; // RGBA of 8 bits, colors in sRGB and not premultiplied, rows without padding.
};

} // namespace reality::renderer
