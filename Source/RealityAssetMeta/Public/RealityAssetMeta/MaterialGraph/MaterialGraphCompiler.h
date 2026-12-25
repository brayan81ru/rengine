#pragma once

#include <RealityAssetMeta/Material/MaterialSource.h>
#include <RealityAssetMeta/MaterialGraph/CompiledMaterialGraph.h>
#include <RealityAssetMeta/MaterialGraph/MaterialGraphDiagnostic.h>

#include <cstdint>
#include <optional>
#include <string_view>
#include <vector>

namespace reality::core
{
class MaterialShaderRegistry;
}

namespace reality::assetmeta
{

class MaterialNodeLibrary;
struct MaterialGraphSource;

// Turns a material graph into the surface function of its shader base, as Unity Shader Graph does: vertices, passes,
// G-buffer and lighting are those of the base, and a graph cannot change them. It runs neither DXC nor anything else, so
// the editor calls it after every change.
//
// The same graph gives the same text in every platform. Adapted from MaterialGraphCompiler of the previous editor of the
// author (C) Brayan Rivas.
//
// Stateless. Threads: safe from any thread.
class MaterialGraphCompiler
{
public:
    MaterialGraphCompiler() = delete;

    // Of the texels of a curve or a gradient, which the shader has as constants. Not a CVar: the preview and the cooker must
    // write the same code.
    static constexpr std::uint32_t kMaxCurveTexels = 64;

    // name: the asset path of the .rmat, for MaterialShaderDesc::m_name. Empty, with at least one error in diagnostics, if the
    // graph has no output node or several, a node fails, or names something that is not in the lists, or is of another
    // type. Warnings are added also when it works: a masked graph without color for the rays, a parameter that nobody
    // reads. An unused parameter stays in the shader, so that disconnecting a node does not lose the values of the instances.
    static std::optional<CompiledMaterialGraph> Compile(const MaterialGraphSource& source, std::string_view name,
                                                        const MaterialNodeLibrary& library,
                                                        const core::MaterialShaderRegistry& shaders,
                                                        std::vector<MaterialGraphDiagnostic>& diagnostics);

    // The master that the graph describes, for MaterialResolver with CompiledMaterialGraph::m_shader: with all its
    // parameters, also those with the default value (docs/formats/rmat.md), and the textures that have an image.
    static MaterialSource MakeMaterial(const MaterialGraphSource& source, std::string_view name);
};

} // namespace reality::assetmeta
