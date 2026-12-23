#pragma once

#include <cstdint>

namespace reality::renderer
{

// A texture that Dear ImGui draws. The Game Thread chooses the value, never used before in the same session;
// ImGuiRenderer relates it to a texture of the GPU, which only exists on the Render Thread.
//
// It is the value of an ImTextureID, whose invalid one is also 0. Two ranges:
// - Below kFirstExternalImGuiTexture, the textures of Dear ImGui, such as the atlas of its fonts: ImGuiTextureUpdate.
// - From there on, images of the engine, of the render graph or of an asset: ImGuiImage. engine::ImGuiImages gives them.
enum class ImGuiTextureId : std::uint32_t
{
    Invalid = 0,
};

inline constexpr std::uint32_t kFirstExternalImGuiTexture = 0x80000000u;

constexpr bool IsExternal(ImGuiTextureId id) noexcept
{
    return static_cast<std::uint32_t>(id) >= kFirstExternalImGuiTexture;
}

} // namespace reality::renderer
