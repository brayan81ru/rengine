#pragma once

#include <RealityCore/Formats/FileString.h>
#include <RealityCore/Formats/MaterialParameterType.h>

#include <cstddef>
#include <type_traits>

namespace reality::core
{

// Value of a parameter of the shader. See MaterialSection::Parameters.
//
// Sorted by name, in byte order, without repeated names. A parameter that the shader has and the file
// does not keeps the default of the shader; one that the shader does not have is ignored with a warning.
struct MaterialParameter
{
    FileString m_name; // Not empty.
    MaterialParameterType m_type = MaterialParameterType::Float; // Validate it before using it as an enum.
    float m_value[4] = {}; // Finite. Components beyond the type are zero. Colors are linear Rec. 709.
};

static_assert(sizeof(MaterialParameter) == 28);
static_assert(alignof(MaterialParameter) == 4);
static_assert(offsetof(MaterialParameter, m_type) == 8);
static_assert(offsetof(MaterialParameter, m_value) == 12);
static_assert(std::is_trivially_copyable_v<MaterialParameter> && std::is_standard_layout_v<MaterialParameter>);

} // namespace reality::core
