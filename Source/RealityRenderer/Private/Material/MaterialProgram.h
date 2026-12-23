#pragma once

#include <RealityRenderCore/Shaders/ShaderPermutation.h>

#include <string>

namespace reality::core
{
struct ShaderBaseDesc;
}

namespace reality::renderer
{

// A variant of a material shader: what decides the shaders of every pass. All the materials with the same one share its
// pipelines, whatever their parameters and textures. The blend mode and the sides are not here: they are the
// MeshPipelineVariant of each object.
struct MaterialProgram
{
    const core::ShaderBaseDesc* shaderBase = nullptr; // Of the registry. Never nullptr in MaterialPrograms.
    std::string shader; // core::MaterialShaderDesc::m_shader: the path of the pixel shaders.
    rendercore::ShaderPermutation options; // All those of the shader, also the ones with their default value.

    bool operator==(const MaterialProgram&) const = default;
};

} // namespace reality::renderer
