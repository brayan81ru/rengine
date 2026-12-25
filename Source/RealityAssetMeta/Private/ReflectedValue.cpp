#include <ReflectedValue.h>

#include <RealityCore/Reflection/TypeInfo.h>

#include <cstddef>
#include <cstring>
#include <string>

namespace reality::assetmeta
{

void ReflectedValue::Copy(const core::TypeInfo& type, void* target, const void* source)
{
    switch (type.m_kind)
    {
    case core::TypeKind::String:
        *static_cast<std::string*>(target) = *static_cast<const std::string*>(source);
        break;
    case core::TypeKind::Array:
    {
        const std::size_t size = type.m_array.m_getSize(source);
        type.m_array.m_resize(target, size);
        for (std::size_t i = 0; i < size; ++i)
        {
            Copy(*type.m_elementType, type.m_array.m_getElement(target, i), type.m_array.m_getConstElement(source, i));
        }
        break;
    }
    case core::TypeKind::Struct:
        for (const core::PropertyInfo& property : type.m_properties)
        {
            Copy(*property.m_type, property.GetPointer(target), property.GetPointer(source));
        }
        break;
    default:
        std::memcpy(target, source, type.m_size);
        break;
    }
}

} // namespace reality::assetmeta
