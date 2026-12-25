#pragma once

#include <RealityAssetMeta/MaterialGraph/MaterialGraphParameter.h>
#include <RealityAssetMeta/MaterialGraph/MaterialGraphTexture.h>
#include <RealityCore/Formats/MaterialBlendMode.h>
#include <RealityCore/NodeGraph/AnnotatedGraph.h>

#include <vector>

namespace reality::assetmeta
{

// The content of a .rmatgraph: a master material whose surface is computed by nodes. docs/formats/rmatgraph.md.
// "Materials/Brick.rmatgraph" is cooked into "Materials/Brick.rmat", with its own shader, and a .rmatinst names that one
// as its parent, like any other master.
//
// The shader base is that of the only output node of the graph. While it is edited it may be incomplete, without an output
// or with a node that names a parameter that is not there: MaterialGraphCompiler says it.
//
// A value type, so a copy is what undo needs. Lifetime: MaterialNodeLibrary, whose schema the graph uses, must outlive it.
struct MaterialGraphSource
{
    explicit MaterialGraphSource(const core::NodeGraphSchema& schema) noexcept
        : m_content(schema)
    {
    }

    core::AnnotatedGraph m_content;
    core::MaterialBlendMode m_blendMode = core::MaterialBlendMode::Opaque;
    bool m_twoSided = false;
    float m_alphaCutoff = 0.5f; // Finite, not negative. Only used by Masked.
    std::vector<MaterialGraphParameter> m_parameters{}; // In the order of the editor. No name is repeated, nor in m_textures.
    std::vector<MaterialGraphTexture> m_textures{}; // Same.
};

} // namespace reality::assetmeta
