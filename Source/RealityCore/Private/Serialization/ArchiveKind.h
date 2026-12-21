#pragma once

#include <RealityCore/Reflection/TypeKind.h>

#include <cstddef>

namespace reality::core
{

// Classification of TypeKind shared by the writer and the reader of archives. Stateless.
class ArchiveKind
{
public:
    static constexpr bool IsInteger(TypeKind kind) noexcept { return kind >= TypeKind::Int8 && kind <= TypeKind::UInt64; }

    static constexpr bool IsNumber(TypeKind kind) noexcept { return kind >= TypeKind::Int8 && kind <= TypeKind::Double; }

    // Encoded bytes of a Bool or a number; zero for any other kind.
    static constexpr std::size_t GetScalarSize(TypeKind kind) noexcept
    {
        switch (kind)
        {
        case TypeKind::Bool:
        case TypeKind::Int8:
        case TypeKind::UInt8: return 1;
        case TypeKind::Int16:
        case TypeKind::UInt16: return 2;
        case TypeKind::Int32:
        case TypeKind::UInt32:
        case TypeKind::Float: return 4;
        case TypeKind::Int64:
        case TypeKind::UInt64:
        case TypeKind::Double: return 8;
        default: return 0;
        }
    }
};

} // namespace reality::core
