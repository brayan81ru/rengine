#pragma once

#include <Material/MaterialOptionValue.h>
#include <Material/MaterialParameterValue.h>

#include <RealityCore/Formats/AssetId.h>
#include <RealityCore/Formats/MaterialBlendMode.h>

#include <string>
#include <vector>

namespace reality::cooker
{

// Everything of a .rmat but its textures, whatever it was made from.
struct MaterialDescription
{
    std::string shader; // MaterialShaderDesc::m_name.
    core::MaterialBlendMode blendMode = core::MaterialBlendMode::Opaque;
    bool twoSided = false;
    float alphaCutoff = 0.5f;
    core::AssetId parent; // The master of an instance. Zero: this is a master.
    std::vector<MaterialParameterValue> parameters; // With different names, in any order.
    std::vector<MaterialOptionValue> options; // Same. Empty in an instance.
};

} // namespace reality::cooker
