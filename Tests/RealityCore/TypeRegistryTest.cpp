#include <RealityCore/Math/Glm.h>
#include <RealityCore/Reflection/TypeBuilder.h>
#include <RealityCore/Reflection/TypeRegistry.h>

#include "ScopedAssertRecorder.h"

#include <doctest/doctest.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <string>
#include <thread>
#include <utility>
#include <vector>

using namespace reality::core;

namespace
{

struct First
{
    std::int32_t m_value = 0;
};

struct Second
{
    std::int32_t m_value = 0;
};

template <std::size_t Index>
struct Filler
{
};

template <std::size_t... Indices>
void RegisterFillers(TypeRegistry& registry, std::index_sequence<Indices...>)
{
    (TypeBuilder<Filler<Indices>>(registry, "Filler" + std::to_string(Indices)), ...);
}

} // namespace

TEST_CASE("TypeRegistry: starts with the built-in types")
{
    const TypeRegistry registry;

    struct Expected
    {
        const char* m_name;
        TypeKind m_kind;
        std::size_t m_size;
        std::uint32_t m_elementCount;
        const char* m_element;
    };
    const std::array<Expected, 19> expected{{
        {"Bool", TypeKind::Bool, 1, 0, nullptr},
        {"Int8", TypeKind::Int8, 1, 0, nullptr},
        {"Int16", TypeKind::Int16, 2, 0, nullptr},
        {"Int32", TypeKind::Int32, 4, 0, nullptr},
        {"Int64", TypeKind::Int64, 8, 0, nullptr},
        {"UInt8", TypeKind::UInt8, 1, 0, nullptr},
        {"UInt16", TypeKind::UInt16, 2, 0, nullptr},
        {"UInt32", TypeKind::UInt32, 4, 0, nullptr},
        {"UInt64", TypeKind::UInt64, 8, 0, nullptr},
        {"Float", TypeKind::Float, 4, 0, nullptr},
        {"Double", TypeKind::Double, 8, 0, nullptr},
        {"String", TypeKind::String, sizeof(std::string), 0, nullptr},
        {"Vec2", TypeKind::Vector, 8, 2, "Float"},
        {"Vec3", TypeKind::Vector, 12, 3, "Float"},
        {"Vec4", TypeKind::Vector, 16, 4, "Float"},
        {"DVec3", TypeKind::Vector, 24, 3, "Double"},
        {"Quat", TypeKind::Vector, 16, 4, "Float"},
        {"DQuat", TypeKind::Vector, 32, 4, "Double"},
        {"Mat4", TypeKind::Vector, 64, 16, "Float"},
    }};

    const std::vector<const TypeInfo*> all = registry.GetAll();
    REQUIRE(all.size() == expected.size());
    for (std::size_t i = 0; i < expected.size(); ++i)
    {
        const TypeInfo& type = *all[i];
        CHECK(type.m_name == expected[i].m_name);
        CHECK(type.m_id == TypeId::FromName(expected[i].m_name));
        CHECK(type.m_kind == expected[i].m_kind);
        CHECK(type.m_size == expected[i].m_size);
        CHECK(type.m_elementCount == expected[i].m_elementCount);
        CHECK(type.m_elementType
              == (expected[i].m_element != nullptr ? registry.FindByName(expected[i].m_element) : nullptr));
        CHECK(registry.FindByName(type.m_name) == &type);
        CHECK(registry.Find(type.m_id) == &type);
        CHECK(registry.Find(type.m_cppType) == &type);
    }
}

TEST_CASE("TypeRegistry: order of the scalars of the GLM types")
{
    std::array<float, 4> quat{};
    const glm::quat rotation = glm::quat::wxyz(4.0f, 1.0f, 2.0f, 3.0f);
    std::memcpy(quat.data(), &rotation, sizeof(quat));
    CHECK(quat == std::array<float, 4>{1.0f, 2.0f, 3.0f, 4.0f});

    std::array<float, 16> scalars{};
    glm::mat4 matrix(0.0f);
    matrix[1][2] = 5.0f; // Column 1, row 2.
    std::memcpy(scalars.data(), &matrix, sizeof(scalars));
    CHECK(scalars[6] == 5.0f);
}

TEST_CASE("TypeRegistry: std::vector types are added on demand, once, also nested")
{
    TypeRegistry registry;
    CHECK(registry.Find<std::vector<float>>() == nullptr);

    const TypeInfo* const nested = registry.Resolve<std::vector<std::vector<float>>>();
    REQUIRE(nested != nullptr);
    CHECK(nested->m_name == "Array<Array<Float>>");
    CHECK(nested->m_kind == TypeKind::Array);
    CHECK(nested->m_elementType == registry.FindByName("Array<Float>"));
    CHECK(nested->m_elementType->m_elementType == registry.Find<float>());
    CHECK(registry.Resolve<std::vector<std::vector<float>>>() == nested);
    CHECK(registry.Resolve<std::vector<First>>() == nullptr); // Element not registered.
}

TEST_CASE("TypeRegistry: Resolve after Freeze does not modify the registry")
{
    TypeRegistry registry;
    const TypeInfo* const added = registry.Resolve<std::vector<std::int32_t>>();
    registry.Freeze();
    const std::vector<const TypeInfo*> before = registry.GetAll();
    const ScopedAssertRecorder asserts;

    CHECK(registry.Resolve<std::vector<float>>() == nullptr);
    CHECK(registry.Resolve<std::vector<std::vector<float>>>() == nullptr);
    CHECK(registry.Resolve<First>() == nullptr);
    CHECK(registry.Resolve<std::vector<std::int32_t>>() == added);
    CHECK(registry.Resolve<float>() == registry.Find<float>());
    CHECK(registry.GetAll() == before);
    CHECK(asserts.GetCount() == 0u);
}

TEST_CASE("TypeRegistry: Resolve is null if the name of the array is taken")
{
    TypeRegistry registry;
    TypeBuilder<First>(registry, "Array<Float>");
    const std::size_t count = registry.GetAll().size();
    const ScopedAssertRecorder asserts;

    CHECK(registry.Resolve<std::vector<float>>() == nullptr);
    CHECK(asserts.GetCount() == 1u);
    CHECK(registry.GetAll().size() == count);

    // Neither is an array of the rejected one.
    CHECK(registry.Resolve<std::vector<std::vector<float>>>() == nullptr);
    CHECK(registry.GetAll().size() == count);
}

TEST_CASE("TypeRegistry: version 0 is refused")
{
    TypeRegistry registry;
    const std::size_t count = registry.GetAll().size();
    const ScopedAssertRecorder asserts;

    TypeBuilder<First>(registry, "First", 0).Property<&First::m_value>("Value");

    CHECK(asserts.GetCount() == 1u);
    CHECK(registry.Find<First>() == nullptr);
    CHECK(registry.FindByName("First") == nullptr);
    CHECK(registry.GetAll().size() == count);
}

TEST_CASE("TypeRegistry: TypeInfo addresses stay valid while the registry grows")
{
    TypeRegistry registry;
    const TypeInfo* const floatType = registry.Find<float>();
    TypeBuilder<First>(registry, "First");
    const TypeInfo* const first = registry.Find<First>();

    const std::size_t count = registry.GetAll().size();
    RegisterFillers(registry, std::make_index_sequence<200>{});
    REQUIRE(registry.GetAll().size() == count + 200);
    registry.Resolve<std::vector<First>>();

    CHECK(registry.Find<float>() == floatType);
    CHECK(registry.Find<First>() == first);
    CHECK(first->m_name == "First");
}

TEST_CASE("TypeRegistry: duplicates and late registrations are refused")
{
    TypeRegistry registry;
    TypeBuilder<First>(registry, "First");
    const std::size_t count = registry.GetAll().size();
    const ScopedAssertRecorder asserts;

    TypeBuilder<Second>(registry, "First").Property<&Second::m_value>("Value"); // Same name.
    CHECK(asserts.GetCount() == 1u);
    CHECK(registry.Find<Second>() == nullptr);

    TypeBuilder<First>(registry, "Other"); // Same C++ type.
    CHECK(asserts.GetCount() == 2u);
    CHECK(registry.FindByName("Other") == nullptr);

    CHECK_FALSE(registry.IsFrozen());
    registry.Freeze();
    CHECK(registry.IsFrozen());

    TypeBuilder<Second>(registry, "Second");
    CHECK(asserts.GetCount() == 3u);
    CHECK(registry.Find<Second>() == nullptr);

    CHECK(registry.GetAll().size() == count);
    CHECK(registry.Find<First>()->m_properties.empty());
}

TEST_CASE("TypeRegistry: a frozen registry is read from several threads")
{
    TypeRegistry registry;
    TypeBuilder<First>(registry, "First").Property<&First::m_value>("Value");
    registry.Freeze();

    std::array<const TypeInfo*, 4> found{};
    {
        std::vector<std::thread> threads;
        for (std::size_t i = 0; i < found.size(); ++i)
        {
            threads.emplace_back([&registry, &found, i] {
                for (int repeat = 0; repeat < 1000; ++repeat)
                {
                    found[i] = registry.FindByName("First");
                }
            });
        }
        for (std::thread& thread : threads)
        {
            thread.join();
        }
    }
    for (const TypeInfo* const type : found)
    {
        CHECK(type == registry.Find<First>());
    }
}
