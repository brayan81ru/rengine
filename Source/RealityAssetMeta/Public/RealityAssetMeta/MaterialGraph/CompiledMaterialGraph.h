#pragma once

#include <RealityCore/Material/MaterialShaderDesc.h>
#include <RealityCore/NodeGraph/NodeId.h>

#include <string>
#include <vector>

namespace reality::assetmeta
{

// What MaterialGraphCompiler makes from a graph: a shader without compiling yet, as one written by hand. A value type.
struct CompiledMaterialGraph
{
    // As GeneratedMaterialShader::m_desc, with the metadata of the graph. m_shader comes from the hash of m_hlsl, and not of
    // the SPIR-V: it only tells whether two results have the same code. Whoever has the SPIR-V replaces it.
    core::MaterialShaderDesc m_shader{};

    // The whole file, to be compiled with Shaders/ as its include directory: the include of the base, the parameters,
    // EvaluateMaterial and Material/SurfacePasses.hlsli. LF. It depends neither on the default values of the parameters, nor on
    // the positions, groups and comments, nor on the nodes that do not reach the output.
    std::string m_hlsl{};

    // The node that wrote each line of m_hlsl, from the first one. No node: a line of the frame. It gives the errors of
    // DXC their node, and lets the view of the code select it.
    std::vector<core::NodeId> m_lineNodes{};
};

} // namespace reality::assetmeta
