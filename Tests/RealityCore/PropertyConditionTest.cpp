#include <RealityCore/Reflection/EnumBuilder.h>
#include <RealityCore/Reflection/PropertyCondition.h>
#include <RealityCore/Reflection/TypeBuilder.h>

#include <doctest/doctest.h>

#include <cstdint>

using namespace reality::core;

namespace
{

enum class Shape : std::uint8_t
{
    Box,
    Ball,
};

struct Conditioned
{
    bool m_on = true;
    Shape m_shape = Shape::Ball;
    std::uint8_t m_count = 3;
    float m_size = 1.0f;
};

} // namespace

TEST_CASE("PropertyCondition: bools, enums and integers, and what is not valid hides nothing")
{
    TypeRegistry registry;
    EnumBuilder<Shape>(registry, "Shape").Value("Box", Shape::Box).Value("Ball", Shape::Ball);
    TypeBuilder<Conditioned>(registry, "Conditioned")
        .Property<&Conditioned::m_on>("On")
        .Property<&Conditioned::m_shape>("Shape")
        .Property<&Conditioned::m_count>("Count")
        .Property<&Conditioned::m_size>("Size");
    const TypeInfo& type = *registry.Find<Conditioned>();
    const Conditioned object;

    CHECK(PropertyCondition::Evaluate(type, &object, "On=true"));
    CHECK_FALSE(PropertyCondition::Evaluate(type, &object, "On!=true"));
    CHECK(PropertyCondition::Evaluate(type, &object, "Shape=Ball"));
    CHECK_FALSE(PropertyCondition::Evaluate(type, &object, "Shape=Box"));
    CHECK(PropertyCondition::Evaluate(type, &object, "Count=3"));
    CHECK_FALSE(PropertyCondition::Evaluate(type, &object, "Count!=3"));

    for (const char* const condition :
         {"", "On", "=true", "On=1", "On = true", "Missing=true", "Shape=Cube", "Count=300", "Count=3x", "Size=1"})
    {
        CAPTURE(condition);
        CHECK_FALSE(PropertyCondition::IsValid(type, condition));
        CHECK(PropertyCondition::Evaluate(type, &object, condition));
    }
}
