#pragma once

#include <RealityCore/Math/Glm.h>
#include <RealityRenderer/ImGui/ImGuiAssetImage.h>
#include <RealityRenderer/ImGui/ImGuiDraw.h>
#include <RealityRenderer/ImGui/ImGuiTextureUpdate.h>
#include <RealityRenderer/ImGui/ImGuiVertex.h>

#include <cstdint>
#include <vector>

namespace reality::renderer
{

// What Dear ImGui draws in a frame: a copy of its ImDrawData, without pointers to it. This module does not include nor
// link Dear ImGui: engine::ImGuiSession fills it, and ImGuiRenderer draws it.
//
// It goes through a rendercore::ProxyBuffer, inside of the proxy of the application, which gives the rules of
// ownership, lifetime and threads. It is not part of SceneProxy: it belongs to the window and not to a scene.
struct ImGuiProxy
{
    // In order. Given only once, so ImGuiRenderer::ApplyTextures must see every frame, also those not presented.
    std::vector<ImGuiTextureUpdate> textures;

    std::vector<ImGuiVertex> vertices;
    std::vector<std::uint32_t> indices; // Of vertices, from its start: those of Dear ImGui are relative to each list.
    std::vector<ImGuiDraw> draws; // In the order of painting: the last one is on top.

    // The assets that the draws show, each one once. Whoever calls ImGuiRenderer::AddPass finds their textures.
    std::vector<ImGuiAssetImage> assets;

    // What covers the whole output, in screen coordinates.
    glm::vec2 displayPosition{0.0f};
    glm::vec2 displaySize{0.0f}; // Zero, such as while minimized: nothing is drawn.

    // Keeps the memory of the vectors, except the pixels.
    void Clear() noexcept
    {
        textures.clear();
        vertices.clear();
        indices.clear();
        draws.clear();
        assets.clear();
        displayPosition = glm::vec2(0.0f);
        displaySize = glm::vec2(0.0f);
    }
};

} // namespace reality::renderer
