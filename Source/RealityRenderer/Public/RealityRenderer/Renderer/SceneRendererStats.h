#pragma once

#include <cstdint>

namespace reality::renderer
{

// Of the last frame declared with SceneRenderer::AddPasses, and of the resources it has.
struct SceneRendererStats
{
    std::uint32_t meshes = 0; // Of SceneProxy::meshes.
    std::uint32_t culledMeshes = 0; // Outside of the view.
    std::uint32_t draws = 0; // In each geometry pass.
    std::uint64_t triangles = 0; // In each geometry pass.

    // On the GPU.
    std::uint32_t loadedMeshes = 0;
    std::uint32_t loadedMaterials = 0;
    std::uint32_t loadedTextures = 0;

    bool operator==(const SceneRendererStats&) const = default;
};

} // namespace reality::renderer
