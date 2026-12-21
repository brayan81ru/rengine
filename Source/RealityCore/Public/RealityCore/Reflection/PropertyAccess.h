#pragma once

#include <RealityCore/Reflection/PropertyInfo.h>
#include <RealityCore/Reflection/TypeInfo.h>

#include <typeindex>
#include <typeinfo>

namespace reality::core
{

// Checked access to the value of a property from code that knows its C++ type:
//
//   if (float* lumens = PropertyAccess::TryGet<float>(property, &light)) { *lumens = 800.0f; }
//
// Stateless. The pointers live as long as the object, which the caller synchronizes.
class PropertyAccess
{
public:
    // nullptr if the property is not exactly a T.
    template <class T>
    static T* TryGet(const PropertyInfo& property, void* object) noexcept
    {
        return Is<T>(property) ? static_cast<T*>(property.GetPointer(object)) : nullptr;
    }

    template <class T>
    static const T* TryGet(const PropertyInfo& property, const void* object) noexcept
    {
        return Is<T>(property) ? static_cast<const T*>(property.GetPointer(object)) : nullptr;
    }

private:
    template <class T>
    static bool Is(const PropertyInfo& property) noexcept
    {
        return property.m_type->m_cppType == std::type_index(typeid(T));
    }
};

} // namespace reality::core
