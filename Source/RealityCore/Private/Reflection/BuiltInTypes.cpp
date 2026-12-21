#include "Reflection/BuiltInTypes.h"

#include <RealityCore/Math/Glm.h>

#include <cstdint>
#include <string>
#include <string_view>
#include <type_traits>
#include <typeinfo>
#include <utility>

namespace reality::core
{
namespace
{

template <class T>
TypeInfo MakeType(std::string_view name, TypeKind kind)
{
    TypeInfo type;
    type.m_name = name;
    type.m_kind = kind;
    type.m_cppType = typeid(T);
    type.m_size = sizeof(T);
    type.m_alignment = alignof(T);
    return type;
}

template <class T>
void AddScalar(TypeRegistry& registry, std::string_view name, TypeKind kind)
{
    registry.Add(MakeType<T>(name, kind));
}

// Scalar is the type of each component, already registered.
template <class T, class Scalar>
void AddVector(TypeRegistry& registry, std::string_view name)
{
    // The components are read as a contiguous array of Scalar.
    static_assert(sizeof(T) % sizeof(Scalar) == 0 && std::is_trivially_copyable_v<T>);

    TypeInfo type = MakeType<T>(name, TypeKind::Vector);
    type.m_elementType = registry.Find<Scalar>();
    type.m_elementCount = static_cast<std::uint32_t>(sizeof(T) / sizeof(Scalar));
    registry.Add(std::move(type));
}

} // namespace

void BuiltInTypes::Register(TypeRegistry& registry)
{
    AddScalar<bool>(registry, "Bool", TypeKind::Bool);
    AddScalar<std::int8_t>(registry, "Int8", TypeKind::Int8);
    AddScalar<std::int16_t>(registry, "Int16", TypeKind::Int16);
    AddScalar<std::int32_t>(registry, "Int32", TypeKind::Int32);
    AddScalar<std::int64_t>(registry, "Int64", TypeKind::Int64);
    AddScalar<std::uint8_t>(registry, "UInt8", TypeKind::UInt8);
    AddScalar<std::uint16_t>(registry, "UInt16", TypeKind::UInt16);
    AddScalar<std::uint32_t>(registry, "UInt32", TypeKind::UInt32);
    AddScalar<std::uint64_t>(registry, "UInt64", TypeKind::UInt64);
    AddScalar<float>(registry, "Float", TypeKind::Float);
    AddScalar<double>(registry, "Double", TypeKind::Double);
    AddScalar<std::string>(registry, "String", TypeKind::String);

    AddVector<glm::vec2, float>(registry, "Vec2");
    AddVector<glm::vec3, float>(registry, "Vec3");
    AddVector<glm::vec4, float>(registry, "Vec4");
    AddVector<glm::dvec3, double>(registry, "DVec3");
    AddVector<glm::quat, float>(registry, "Quat");
    AddVector<glm::dquat, double>(registry, "DQuat");
    AddVector<glm::mat4, float>(registry, "Mat4");
}

} // namespace reality::core
