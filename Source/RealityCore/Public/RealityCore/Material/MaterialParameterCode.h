#pragma once

#include <string>

namespace reality::core
{

struct MaterialShaderDesc;

// Writes the HLSL that reads the block of a material: the struct MaterialParameters, with a member for each parameter
// and texture, and LoadMaterialParameters. See docs/architecture/materials.md.
//
// The cooker puts it in the code of each graph. For a material shader written by hand, the result is committed next to
// it as MaterialParameters.hlsli, and a test compares both: the C++ description is the only source, and changing it
// without the HLSL fails. It cannot be checked as the structs of ShaderTypes/, because SPIR-V has no layout for what is
// read from a raw buffer.
//
// Pure functions.
class MaterialParameterCode
{
public:
    MaterialParameterCode() = delete;

    // The whole file, with '\n', the include guard and a comment that says that it is generated. Deterministic.
    static std::string Write(const MaterialShaderDesc& desc);
};

} // namespace reality::core
