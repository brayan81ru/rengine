#pragma once

#include <cstdint>

namespace reality::renderer
{

// The same bytes as an ImDrawVert, so that they are copied at once: engine::ImGuiSession checks it. Also ImGuiVertex of
// Shaders/ImGui/ImGui.hlsl, an element of a structured buffer. Scalars and not vectors: a float2 would align the
// structure to 8 bytes in the shader, and its stride would be 24.
struct ImGuiVertex
{
    float x = 0.0f; // In the units of ImGuiProxy::displaySize.
    float y = 0.0f;
    float u = 0.0f;
    float v = 0.0f;
    std::uint32_t color = 0; // RGBA of 8 bits, R in the lowest ones. RGB in sRGB, not premultiplied.
};

static_assert(sizeof(ImGuiVertex) == 20);

} // namespace reality::renderer
