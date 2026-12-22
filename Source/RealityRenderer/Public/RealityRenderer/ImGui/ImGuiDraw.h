#pragma once

#include <RealityCore/Math/Glm.h>
#include <RealityRenderer/ImGui/ImGuiTextureId.h>

#include <cstdint>

namespace reality::renderer
{

// Triangles with the same texture and clipping. See ImGuiProxy.
struct ImGuiDraw
{
    glm::vec4 clip{0.0f}; // xy top left, zw bottom right, in the units and origin of the vertices.
    ImGuiTextureId texture = ImGuiTextureId::Invalid;
    std::uint32_t firstIndex = 0; // In ImGuiProxy::indices.
    std::uint32_t indexCount = 0; // A multiple of 3.
};

} // namespace reality::renderer
