#pragma once

#include <RealityCore/Formats/AssetId.h>

#include <vector>

namespace reality::engine
{

// Draws a mesh where its entity is. Without a transform, or while the mesh is loading, nothing is drawn.
//
// Plain data: change it freely. It keeps no asset loaded by itself, see RenderAssets. Threads: see World.
struct MeshComponent
{
    core::AssetId m_mesh; // A .rmesh. Zero: none.

    // Materials, .rmat, masters or instances, that replace those of the mesh, by slot. Zero, or a slot out of the
    // vector: the one of the mesh. What is beyond the slots of the mesh is ignored.
    std::vector<core::AssetId> m_materials;

    bool m_isVisible = true; // Hidden, it still keeps its assets loaded.
    // The materials that blend never do. The shadow of an entity whose Mobility is not Movable is cached.
    bool m_castShadows = true;
};

} // namespace reality::engine
