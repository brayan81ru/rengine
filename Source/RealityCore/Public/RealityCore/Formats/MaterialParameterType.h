#pragma once

#include <cstdint>

namespace reality::core
{

// Type of a MaterialParameter. Stored in files: append only.
enum class MaterialParameterType : std::uint32_t
{
    Float = 1,
    Float2 = 2,
    Float3 = 3,
    Float4 = 4,
};

} // namespace reality::core
