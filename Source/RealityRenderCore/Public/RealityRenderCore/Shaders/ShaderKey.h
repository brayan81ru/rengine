#pragma once

#include <RealityRenderCore/Shaders/ShaderPermutation.h>

#include <nvrhi/nvrhi.h>

#include <string>

namespace reality::rendercore
{

// Identifies a compiled shader: one entry point of one HLSL file, in one variant.
struct ShaderKey
{
    // UTF-8, relative to Shaders/, with '/' and without extension, such as "Sandbox/Quad".
    std::string path;
    std::string entry; // Such as "mainPS".
    // A single stage. It must be the one of the entry point.
    nvrhi::ShaderType stage = nvrhi::ShaderType::None;
    ShaderPermutation permutation;

    // "<path>.<entry>" or "<path>.<entry>.<permutation>", such as "Sandbox/Quad.mainPS.FOG-1". For logs, and
    // for the names of files. It does not include the stage, because an entry point has only one.
    std::string ToString() const;

    bool operator==(const ShaderKey&) const = default;
};

} // namespace reality::rendercore
