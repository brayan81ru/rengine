#pragma once

#include <RealityCore/Math/Glm.h>

#include <cstdint>

namespace reality::renderer
{

// Bits of ImGuiConstants::textureFlags, the TEXTURE_* of the shader.
inline constexpr std::uint32_t kImGuiTextureEncoded = 1; // It gives codes of sRGB, not linear values.
inline constexpr std::uint32_t kImGuiTextureOpaque = 2; // Its alpha is ignored.

// ImGuiConstants of Shaders/ImGui/ImGui.hlsl, push constants, one for each ImGuiDraw. See ViewConstants.
//
// Bindings of the shader, after the sets of the bindless tables and with every offset 0:
//   0  StructuredBuffer<ImGuiVertex>
//   1  StructuredBuffer<uint>, the indices
//   2  SamplerState, linear and clamp
//   -  push constants (slot 3 for NVRHI)
// The draws are not indexed: SV_VertexID + firstIndex is the place in the indices.
struct ImGuiConstants
{
    glm::vec2 scale{1.0f}; // Clip space = position * scale + translation.
    glm::vec2 translation{0.0f};
    std::uint32_t firstIndex = 0; // Of the draw. Added to SV_VertexID, which starts at 0.
    std::uint32_t texture = 0; // rhi::BindlessTextureIndex, 2D.
    std::uint32_t isOutputSrgb = 1; // The hardware encodes what the shader writes.
    std::uint32_t textureFlags = 0; // kImGuiTexture*.
};

static_assert(sizeof(ImGuiConstants) == 32);

} // namespace reality::renderer
