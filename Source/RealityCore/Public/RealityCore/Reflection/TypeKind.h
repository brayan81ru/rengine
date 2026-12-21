#pragma once

#include <cstdint>

namespace reality::core
{

// Shape of a reflected type. The numbers are stored in files: never change nor reuse them.
enum class TypeKind : std::uint8_t
{
    Bool = 1,
    Int8 = 2,
    Int16 = 3,
    Int32 = 4,
    Int64 = 5,
    UInt8 = 6,
    UInt16 = 7,
    UInt32 = 8,
    UInt64 = 9,
    Float = 10,
    Double = 11,
    String = 12, // std::string in UTF-8.
    Enum = 13, // Underlying integer type plus named values.
    Vector = 14, // Fixed number of contiguous scalars: glm::vec3, glm::quat, glm::mat4.
    Array = 15, // std::vector of any reflected type.
    Struct = 16, // Named properties.
};

} // namespace reality::core
