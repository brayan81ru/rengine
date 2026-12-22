#include <RealityCore/Reflection/PropertyPath.h>
#include <RealityCore/Reflection/PropertyTarget.h>
#include <RealityCore/Reflection/TypeBuilder.h>
#include <RealityCore/Reflection/TypeRegistry.h>
#include <RealityCore/Reflection/ValueComparer.h>

#include <doctest/doctest.h>

#include <limits>
#include <string>
#include <vector>

using namespace reality::core;

namespace
{

struct PathInner
{
    float m_number = 0.0f;
    std::string m_text;
};

struct PathOuter
{
    PathInner m_inner;
    std::vector<PathInner> m_list;
    std::int32_t m_old = 0;
};

const TypeInfo& Register(TypeRegistry& registry)
{
    TypeBuilder<PathInner>(registry, "PathInner")
        .Property<&PathInner::m_number>("Number")
        .Property<&PathInner::m_text>("Text");
    TypeBuilder<PathOuter>(registry, "PathOuter")
        .Property<&PathOuter::m_inner>("Inner")
        .Property<&PathOuter::m_list>("List")
        .DeprecatedProperty<&PathOuter::m_old>("Old");
    registry.Freeze();
    return *registry.Find<PathOuter>();
}

} // namespace

TEST_CASE("PropertyPath goes through structs and not through arrays")
{
    TypeRegistry registry;
    const TypeInfo& type = Register(registry);
    PathOuter object;
    object.m_list.resize(1);
    CHECK(PropertyPath::Find(type, &object, "Inner.Number").m_value == &object.m_inner.m_number);
    CHECK(PropertyPath::Find(type, &object, "Inner").m_value == &object.m_inner);
    CHECK(PropertyPath::Find(type, &object, "List").m_value == &object.m_list);
    for (const char* path : {"", ".", "Inner.", ".Inner", "List.Number", "Inner.Number.X", "Old", "Missing"})
    {
        CAPTURE(path);
        CHECK(PropertyPath::Find(type, &object, path).m_type == nullptr);
    }
}

TEST_CASE("ValueComparer compares what would be stored")
{
    TypeRegistry registry;
    const TypeInfo& type = Register(registry);
    PathOuter a;
    a.m_list = {{1.0f, "one"}};
    PathOuter b = a;
    b.m_old = 7; // Deprecated.
    CHECK(ValueComparer::AreEqual(type, &a, &b));
    b.m_list[0].m_text = "two";
    CHECK_FALSE(ValueComparer::AreEqual(type, &a, &b));
    b = a;
    b.m_list.push_back({});
    CHECK_FALSE(ValueComparer::AreEqual(type, &a, &b));
    b = a;
    b.m_inner.m_number = -0.0f;
    CHECK_FALSE(ValueComparer::AreEqual(type, &a, &b));
    a.m_inner.m_number = b.m_inner.m_number = std::numeric_limits<float>::quiet_NaN();
    CHECK(ValueComparer::AreEqual(type, &a, &b));
}
