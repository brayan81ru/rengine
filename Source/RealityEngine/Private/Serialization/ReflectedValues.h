#pragma once

#include <RealityCore/Reflection/TypeInfo.h>
#include <RealityCore/Reflection/TypeRegistry.h>
#include <RealityEngine/Serialization/ComponentType.h>

#include "Serialization/ExpandedComponent.h"

#include <cstddef>
#include <optional>
#include <typeindex>
#include <typeinfo>

namespace reality::engine
{

// Work on values that are only known through their reflection. Stateless.
class ReflectedValues
{
public:
    ReflectedValues() = delete;

    // Calls function(T&) for every T inside of the value, also itself, in structs and arrays. Deprecated properties
    // are not visited, and neither is what is inside of a T.
    template <class T, class Function>
    static void ForEach(const core::TypeInfo& type, void* value, const Function& function)
    {
        if (type.m_cppType == std::type_index(typeid(T)))
        {
            function(*static_cast<T*>(value));
        }
        else if (type.m_kind == core::TypeKind::Struct)
        {
            for (const core::PropertyInfo& property : type.m_properties)
            {
                if (!property.m_isDeprecated)
                {
                    ForEach<T>(*property.m_type, property.GetPointer(value), function);
                }
            }
        }
        else if (type.m_kind == core::TypeKind::Array)
        {
            const std::size_t count = type.m_array.m_getSize(value);
            for (std::size_t index = 0; index < count; ++index)
            {
                ForEach<T>(*type.m_elementType, type.m_array.m_getElement(value, index), function);
            }
        }
    }

    // A component with its default values.
    static ExpandedComponent Make(const ComponentType& type);

    // What would be saved of value, an object of the type, in a new one. Nothing if it cannot be stored.
    static std::optional<ExpandedComponent> Copy(const core::TypeRegistry& types, const ComponentType& type,
                                                 const void* value);
};

} // namespace reality::engine
