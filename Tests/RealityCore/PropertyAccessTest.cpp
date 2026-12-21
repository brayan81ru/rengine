#include <RealityCore/Reflection/PropertyAccess.h>
#include <RealityCore/Reflection/TypeBuilder.h>

#include "AllocationCounter.h"

#include <doctest/doctest.h>

#include <cstddef>
#include <string>
#include <utility>

using namespace reality::core;

namespace
{

struct Lamp
{
    float m_lumens = 0.0f;
    std::string m_name;
};

} // namespace

TEST_CASE("PropertyAccess: typed access only for the exact type, without allocations")
{
    TypeRegistry registry;
    TypeBuilder<Lamp>(registry, "Lamp").Property<&Lamp::m_lumens>("Lumens").Property<&Lamp::m_name>("Name");
    registry.Freeze();

    Lamp lamp;
    const std::size_t allocations = AllocationCounter::GetCount();

    const TypeInfo* const type = registry.Find<Lamp>();
    REQUIRE(type != nullptr);
    const PropertyInfo& lumens = type->m_properties[0];

    float* const value = PropertyAccess::TryGet<float>(lumens, &lamp);
    REQUIRE(value == &lamp.m_lumens);
    *value = 800.0f;
    CHECK(lamp.m_lumens == 800.0f);

    const float* const read = PropertyAccess::TryGet<float>(lumens, &std::as_const(lamp));
    CHECK(read == &lamp.m_lumens);
    CHECK(PropertyAccess::TryGet<double>(lumens, &lamp) == nullptr);
    CHECK(PropertyAccess::TryGet<std::string>(type->m_properties[1], &lamp) == &lamp.m_name);

    CHECK(AllocationCounter::GetCount() == allocations);
}
