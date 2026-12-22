#pragma once

#include <cstdint>

namespace reality::renderer
{

// A texture of Dear ImGui, such as the atlas of its fonts. The Game Thread chooses the value, never used before in the
// same session; ImGuiRenderer relates it to a rhi::BindlessTextureIndex, which only exists on the Render Thread.
//
// It is the value of an ImTextureID, whose invalid one is also 0.
enum class ImGuiTextureId : std::uint32_t
{
    Invalid = 0,
};

} // namespace reality::renderer
