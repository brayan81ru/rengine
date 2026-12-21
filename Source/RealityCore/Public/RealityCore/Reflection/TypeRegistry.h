#pragma once

#include <RealityCore/Reflection/ArrayAccess.h>
#include <RealityCore/Reflection/TypeId.h>
#include <RealityCore/Reflection/TypeInfo.h>

#include <memory>
#include <string_view>
#include <typeindex>
#include <typeinfo>
#include <utility>
#include <vector>

namespace reality::core
{

// Set of reflected types. Two phases: registration, and read-only use after Freeze.
// Register types with TypeBuilder and EnumBuilder.
//
// It starts with the built-in types: "Bool", "Int8" to "Int64", "UInt8" to "UInt64", "Float",
// "Double", "String", and the GLM types "Vec2", "Vec3", "Vec4", "DVec3", "Quat", "DQuat" (stored as
// x, y, z, w) and "Mat4" (column by column). Integers are the std::intN_t types: on some platforms
// long, long long or std::size_t are different types, which are not registered.
//
// Ownership: owns the TypeInfos. The application owns the registry and passes it by reference;
// there is no global instance. Each module offers a function that registers its types.
// Lifetime: must outlive every TypeInfo pointer and serializer that uses it.
// Threads: one thread until Freeze; then every const function is safe from any thread, without
// locks. Hand it over to other threads only after Freeze.
class TypeRegistry
{
public:
    TypeRegistry();
    ~TypeRegistry();

    TypeRegistry(const TypeRegistry&) = delete;
    TypeRegistry& operator=(const TypeRegistry&) = delete;

    // For the builders. Computes m_id from the name and returns the stored copy, writable until
    // Freeze. Asserts, and does not register the type, if frozen, if the version is 0, if the name,
    // its hash or the C++ type are already registered or if a required element type is missing.
    TypeInfo& Add(TypeInfo type);

    // Ends the registration.
    void Freeze() noexcept;
    bool IsFrozen() const noexcept;

    // nullptr if not registered.
    const TypeInfo* Find(TypeId id) const noexcept;
    const TypeInfo* Find(std::type_index cppType) const noexcept;
    const TypeInfo* FindByName(std::string_view name) const noexcept;

    template <class T>
    const TypeInfo* Find() const noexcept
    {
        return Find(std::type_index(typeid(T)));
    }

    // Like Find, but registers std::vector types on demand, as "Array<ElementName>". nullptr if T,
    // or the element of the array, is not registered. Once frozen it never modifies the registry, so
    // a std::vector type that was not added before is nullptr too. nullptr as well, after the assert
    // of Add, if the array is rejected.
    template <class T>
    const TypeInfo* Resolve()
    {
        if constexpr (kIsStdVector<T>)
        {
            if (const TypeInfo* const existing = Find<T>())
            {
                return existing;
            }
            if (IsFrozen())
            {
                return nullptr;
            }
            const TypeInfo* const element = Resolve<typename T::value_type>();
            if (element == nullptr)
            {
                return nullptr;
            }
            TypeInfo array;
            array.m_name = "Array<" + element->m_name + ">";
            array.m_kind = TypeKind::Array;
            array.m_cppType = typeid(T);
            array.m_size = sizeof(T);
            array.m_alignment = alignof(T);
            array.m_elementType = element;
            array.m_array = ArrayAccess::Of<T>();
            Add(std::move(array));
            return Find<T>(); // Null if rejected.
        }
        else
        {
            return Find<T>();
        }
    }

    // In registration order.
    std::vector<const TypeInfo*> GetAll() const;

private:
    struct Impl;
    std::unique_ptr<Impl> m_impl;
};

} // namespace reality::core
