#pragma once

#include <cstdint>

namespace reality::core
{

// Alternatives of GraphValue, in the same order. The numbers are stored in files: append, never change them.
enum class GraphValueType : std::uint8_t
{
    None = 0,
    Bool = 1,
    Int = 2, // 64 bits. A backend with narrower integers rejects what does not fit.
    Float = 3,
    Double = 4,
    Vec2 = 5,
    Vec3 = 6,
    Vec4 = 7,
    DVec3 = 8, // World positions.
    Quat = 9,
    String = 10, // UTF-8: names, asset paths.
    Object = 11, // Any reflected type, such as a curve. See GraphObject.
};

} // namespace reality::core
