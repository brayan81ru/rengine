#include <RealityCore/Reflection/ValueComparer.h>

#include <RealityCore/Reflection/TypeInfo.h>

#include "Serialization/ArchiveKind.h"

#include <cstddef>
#include <cstring>
#include <string>

namespace reality::core
{

bool ValueComparer::AreEqual(const TypeInfo& type, const void* a, const void* b) noexcept
{
    switch (type.m_kind)
    {
    case TypeKind::Bool: return *static_cast<const bool*>(a) == *static_cast<const bool*>(b);
    case TypeKind::String: return *static_cast<const std::string*>(a) == *static_cast<const std::string*>(b);
    case TypeKind::Enum: return std::memcmp(a, b, ArchiveKind::GetScalarSize(type.m_elementType->m_kind)) == 0;
    case TypeKind::Vector:
        return std::memcmp(a, b, type.m_elementCount * ArchiveKind::GetScalarSize(type.m_elementType->m_kind)) == 0;
    case TypeKind::Array:
    {
        const std::size_t count = type.m_array.m_getSize(a);
        if (count != type.m_array.m_getSize(b))
        {
            return false;
        }
        for (std::size_t index = 0; index < count; ++index)
        {
            if (!AreEqual(*type.m_elementType, type.m_array.m_getConstElement(a, index),
                          type.m_array.m_getConstElement(b, index)))
            {
                return false;
            }
        }
        return true;
    }
    case TypeKind::Struct:
        for (const PropertyInfo& property : type.m_properties)
        {
            if (!property.m_isDeprecated
                && !AreEqual(*property.m_type, property.GetPointer(a), property.GetPointer(b)))
            {
                return false;
            }
        }
        return true;
    default: return std::memcmp(a, b, ArchiveKind::GetScalarSize(type.m_kind)) == 0; // Numbers, by their bits.
    }
}

} // namespace reality::core
