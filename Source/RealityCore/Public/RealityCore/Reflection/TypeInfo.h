#pragma once

#include <RealityCore/Reflection/ArrayAccess.h>
#include <RealityCore/Reflection/EnumValue.h>
#include <RealityCore/Reflection/Metadata.h>
#include <RealityCore/Reflection/PropertyInfo.h>
#include <RealityCore/Reflection/TypeId.h>
#include <RealityCore/Reflection/TypeKind.h>

#include <cstddef>
#include <cstdint>
#include <string>
#include <typeindex>
#include <typeinfo>
#include <vector>

namespace reality::core
{

// Description of a reflected type. Filled by TypeBuilder and EnumBuilder.
//
// Ownership: owned by its TypeRegistry, at a stable address, until the registry is destroyed.
// Threads: written only before TypeRegistry::Freeze; immutable, and safe to read, afterwards.
struct TypeInfo
{
    std::string m_name;
    TypeId m_id;
    TypeKind m_kind = TypeKind::Struct;
    std::type_index m_cppType{typeid(void)}; // Only for lookups in this process.
    std::size_t m_size = 0;
    std::size_t m_alignment = 0;

    // Array: its elements. Vector: its scalars. Enum: the underlying integer. Null otherwise.
    const TypeInfo* m_elementType = nullptr;
    std::uint32_t m_elementCount = 0; // Vector only.
    ArrayAccess m_array; // Array only.
    std::vector<EnumValue> m_enumValues; // Enum only, in registration order.

    // The rest is for Struct only.
    std::vector<PropertyInfo> m_properties; // In registration order.

    // Increase it when the meaning of the data changes. Adding or removing properties does not
    // require it. Starts at 1.
    std::uint32_t m_version = 1;

    // Called after loading an object stored with an older version, with every property that still
    // exists already read. Null if there is nothing to convert.
    void (*m_upgrade)(void* object, std::uint32_t storedVersion) = nullptr;

    Metadata m_metadata; // Of any kind of type.
};

} // namespace reality::core
