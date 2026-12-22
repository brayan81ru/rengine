#pragma once

#include <Shader/ShaderLayoutRequest.h>
#include <Shader/ShaderTools.h>

#include <string>

namespace reality::cooker
{

// Collects the structs of every shader built from one HLSL file and writes their header.
class ShaderLayoutGenerator
{
public:
    // Each input is validated with spirv-val before it is read. Fails if two of them lay out a struct with
    // the same name in different ways.
    static bool Generate(const ShaderLayoutRequest& request, const ShaderTools& tools, std::string& error);
};

} // namespace reality::cooker
