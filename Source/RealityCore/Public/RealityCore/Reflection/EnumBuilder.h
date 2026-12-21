#pragma once

#include <RealityCore/Reflection/EnumValue.h>
#include <RealityCore/Reflection/TypeInfo.h>
#include <RealityCore/Reflection/TypeKind.h>
#include <RealityCore/Reflection/TypeRegistry.h>

#include <cstdint>
#include <string>
#include <string_view>
#include <type_traits>
#include <typeinfo>
#include <utility>

namespace reality::core
{

// Registers an enum and its values:
//
//   EnumBuilder<LightKind>(registry, "LightKind").Value("Point", LightKind::Point);
//
// The underlying type must be a std::intN_t or std::uintN_t, and it must be fixed: a scoped enum, or
// an unscoped one declared with ": type". Without it, loading a number outside the range of the
// enumerators would be undefined behavior.
// Lifetime and threads: as TypeBuilder.
template <class E>
class EnumBuilder
{
    static_assert(std::is_enum_v<E>);

public:
    EnumBuilder(TypeRegistry& registry, std::string_view name)
        : m_type(&registry.Add(MakeType(registry, name)))
    {
    }

    EnumBuilder& Value(std::string_view name, E value)
    {
        m_type->m_enumValues.push_back(EnumValue{std::string(name), static_cast<std::int64_t>(value)});
        return *this;
    }

private:
    static TypeInfo MakeType(TypeRegistry& registry, std::string_view name)
    {
        TypeInfo type;
        type.m_name = name;
        type.m_kind = TypeKind::Enum;
        type.m_cppType = typeid(E);
        type.m_size = sizeof(E);
        type.m_alignment = alignof(E);
        type.m_elementType = registry.template Resolve<std::underlying_type_t<E>>();
        return type;
    }

    TypeInfo* m_type;
};

} // namespace reality::core
