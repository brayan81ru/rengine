#pragma once

#include <RealityCore/Formats/MaterialParameterType.h>

#include <array>
#include <string>

namespace reality::cooker
{

// A value that a material gives to a parameter of its shader.
struct MaterialParameterValue
{
    std::string name;
    core::MaterialParameterType type = core::MaterialParameterType::Float;
    std::array<float, 4> value{}; // Finite, without -0. Components beyond the type are zero.
};

} // namespace reality::cooker
