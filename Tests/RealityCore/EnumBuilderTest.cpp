#include <RealityCore/Reflection/EnumBuilder.h>

#include "ScopedAssertRecorder.h"

#include <doctest/doctest.h>

#include <cstdint>
#include <limits>

using namespace reality::core;

namespace
{

enum class Shape : std::int16_t
{
    Sphere = -1,
    Box = 7,
};

enum class Huge : std::uint64_t
{
    Top = std::numeric_limits<std::uint64_t>::max(),
};

enum class Letter : char
{
    A = 'a',
};

} // namespace

TEST_CASE("EnumBuilder: values in registration order with their underlying type")
{
    TypeRegistry registry;
    EnumBuilder<Shape>(registry, "Shape").Value("Sphere", Shape::Sphere).Value("Box", Shape::Box);
    EnumBuilder<Huge>(registry, "Huge").Value("Top", Huge::Top);
    registry.Freeze();

    const TypeInfo* const shape = registry.Find<Shape>();
    REQUIRE(shape != nullptr);
    CHECK(shape->m_kind == TypeKind::Enum);
    CHECK(shape->m_size == sizeof(Shape));
    CHECK(shape->m_elementType == registry.Find<std::int16_t>());
    REQUIRE(shape->m_enumValues.size() == 2u);
    CHECK(shape->m_enumValues[0].m_name == "Sphere");
    CHECK(shape->m_enumValues[0].m_value == -1);
    CHECK(shape->m_enumValues[1].m_value == 7);

    const TypeInfo* const huge = registry.Find<Huge>();
    REQUIRE(huge != nullptr);
    CHECK(static_cast<std::uint64_t>(huge->m_enumValues[0].m_value) == static_cast<std::uint64_t>(Huge::Top));
}

TEST_CASE("EnumBuilder: an underlying type that is not registered is rejected")
{
    TypeRegistry registry;
    const ScopedAssertRecorder asserts;
    EnumBuilder<Letter>(registry, "Letter").Value("A", Letter::A);

    CHECK(asserts.GetCount() == 1u);
    CHECK(registry.Find<Letter>() == nullptr);
    CHECK(registry.FindByName("Letter") == nullptr);
}
