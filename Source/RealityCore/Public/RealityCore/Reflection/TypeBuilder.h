#pragma once

#include <RealityCore/Assert/Assert.h>
#include <RealityCore/Hash/Fnv1a64.h>
#include <RealityCore/Reflection/MemberPointerTraits.h>
#include <RealityCore/Reflection/Metadata.h>
#include <RealityCore/Reflection/PropertyInfo.h>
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

// Registers a struct and its properties:
//
//   TypeBuilder<Light>(registry, "Light", 2)
//       .Property<&Light::m_color>("Color")
//       .Property<&Light::m_lumens>("Lumens", {{"Min", 0.0}})
//       .DeprecatedProperty<&Light::m_watts>("Watts")
//       .Upgrade<&UpgradeLight>(); // void UpgradeLight(Light& light, std::uint32_t storedVersion)
//
// Private members can be registered from a static member function of the type.
// The type of each property must be registered before, except std::vector, which is added when
// needed; a type may contain a std::vector of itself.
//
// Lifetime: a temporary. Must not be used after TypeRegistry::Freeze.
// Threads: the one that fills the registry.
template <class T>
class TypeBuilder
{
    static_assert(std::is_class_v<T> && !std::is_const_v<T>);

public:
    TypeBuilder(TypeRegistry& registry, std::string_view name, std::uint32_t version = 1)
        : m_registry(&registry)
        , m_type(&registry.Add(MakeType(name, version)))
    {
    }

    template <auto Member>
    TypeBuilder& Property(std::string_view name, Metadata metadata = {})
    {
        AddProperty<Member>(name, std::move(metadata), false);
        return *this;
    }

    // See PropertyInfo::m_isDeprecated.
    template <auto Member>
    TypeBuilder& DeprecatedProperty(std::string_view name)
    {
        AddProperty<Member>(name, {}, true);
        return *this;
    }

    // See TypeInfo::m_upgrade.
    template <auto Function>
    TypeBuilder& Upgrade()
    {
        static_assert(std::is_invocable_v<decltype(Function), T&, std::uint32_t>);
        m_type->m_upgrade = [](void* object, std::uint32_t storedVersion)
        { Function(*static_cast<T*>(object), storedVersion); };
        return *this;
    }

    // Annotates the type itself.
    TypeBuilder& Meta(std::string_view key, MetadataValue value)
    {
        m_type->m_metadata.insert_or_assign(std::string(key), std::move(value));
        return *this;
    }

private:
    static TypeInfo MakeType(std::string_view name, std::uint32_t version)
    {
        TypeInfo type;
        type.m_name = name;
        type.m_kind = TypeKind::Struct;
        type.m_cppType = typeid(T);
        type.m_size = sizeof(T);
        type.m_alignment = alignof(T);
        type.m_version = version;
        return type;
    }

    template <auto Member>
    void AddProperty(std::string_view name, Metadata metadata, bool isDeprecated)
    {
        static_assert(std::is_member_object_pointer_v<decltype(Member)>);
        using Traits = MemberPointerTraits<std::remove_cv_t<decltype(Member)>>;
        static_assert(std::is_base_of_v<typename Traits::Class, T>);
        static_assert(!std::is_const_v<typename Traits::Value>);

        const TypeInfo* const valueType = m_registry->template Resolve<typename Traits::Value>();
        if (valueType == nullptr)
        {
            REALITY_ASSERT_MSG(valueType != nullptr, "The type of the property is not registered");
            return;
        }

        PropertyInfo property;
        property.m_name = name;
        property.m_nameHash = Fnv1a64::Hash(name);
        property.m_type = valueType;
        property.m_access = [](void* object) noexcept -> void* { return &(static_cast<T*>(object)->*Member); };
        property.m_isDeprecated = isDeprecated;
        property.m_metadata = std::move(metadata);

        for (const PropertyInfo& existing : m_type->m_properties)
        {
            if (existing.m_nameHash == property.m_nameHash)
            {
                REALITY_ASSERT_MSG(existing.m_nameHash != property.m_nameHash, "Duplicated property name");
                return;
            }
        }
        m_type->m_properties.push_back(std::move(property));
    }

    TypeRegistry* m_registry;
    TypeInfo* m_type;
};

} // namespace reality::core
