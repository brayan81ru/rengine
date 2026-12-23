#pragma once

#include "Material/MaterialProgramId.h"

#include <RealityCore/Formats/MaterialBlendMode.h>
#include <RealityCore/Material/MaterialLayout.h>

#include <cstddef>
#include <memory>
#include <vector>

namespace reality::core
{
struct MaterialShaderDesc;
}

namespace reality::renderer
{

// A .rmat without a parent: a material shader with everything static decided. Its instances share all of this and only
// change the values of their blocks, so they never need another pipeline.
//
// Ownership: MaterialLibrary. Threads: the Render Thread.
struct MaterialMaster
{
    // Of the registry, without owning it, or of the file of a graph, owned.
    std::shared_ptr<const core::MaterialShaderDesc> shader;
    core::MaterialLayout layout; // Of shader.
    MaterialProgramId program = MaterialProgramId::Fallback;
    core::MaterialBlendMode blendMode = core::MaterialBlendMode::Opaque;
    bool isTwoSided = false;

    // A whole block, of layout.GetSize() bytes: the defaults of the shader with the values of the file on top. Each
    // instance starts from a copy. Without what changes while running, which only MaterialLibrary has.
    std::vector<std::byte> block;
};

} // namespace reality::renderer
