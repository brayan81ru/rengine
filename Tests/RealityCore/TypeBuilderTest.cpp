#include <RealityCore/Math/Glm.h>
#include <RealityCore/Reflection/EnumBuilder.h>
#include <RealityCore/Reflection/PropertyAccess.h>
#include <RealityCore/Reflection/TypeBuilder.h>

#include "ScopedAssertRecorder.h"

#include <doctest/doctest.h>

#include <cstdint>
#include <string>
#include <variant>
#include <vector>

using namespace reality::core;

namespace
{

enum class Kind : std::uint8_t
{
    Point,
    Spot,
};

struct Base
{
    bool m_isEnabled = false;
};

// Not standard layout: offsetof would not be valid here.
class Light : public Base
{
public:
    static void Register(TypeRegistry& registry)
    {
        TypeBuilder<Light>(registry, "Light", 2)
            .Property<&Light::m_isEnabled>("Enabled")
            .Property<&Light::m_kind>("Kind")
            .Property<&Light::m_position>("Position")
            .Property<&Light::m_lumens>("Lumens", {{"Min", 0.0}, {"Unit", "lm"}, {"Step", 10}, {"Slider", true}})
            .Property<&Light::m_tags>("Tags")
            .DeprecatedProperty<&Light::m_watts>("Watts")
            .Upgrade<&Light::UpgradeFrom>()
            .Meta("Category", std::string("Lighting"));
    }

    virtual ~Light() = default;

    static void UpgradeFrom(Light& light, std::uint32_t storedVersion)
    {
        if (storedVersion < 2)
        {
            light.m_lumens = light.m_watts * 683.0f;
        }
    }

    float GetLumens() const noexcept { return m_lumens; }

private:
    Kind m_kind = Kind::Point;
    glm::dvec3 m_position{0.0};
    float m_lumens = 100.0f;
    std::vector<std::string> m_tags;
    float m_watts = 0.0f;
};

struct Node
{
    std::vector<Node> m_children;
};

struct Unknown
{
};

struct Holder
{
    Unknown m_unknown;
    std::int32_t m_first = 0;
    std::int32_t m_second = 0;
};

void RegisterAll(TypeRegistry& registry)
{
    EnumBuilder<Kind>(registry, "Kind").Value("Point", Kind::Point).Value("Spot", Kind::Spot);
    Light::Register(registry);
    registry.Freeze();
}

const PropertyInfo* FindProperty(const TypeInfo& type, const std::string& name)
{
    for (const PropertyInfo& property : type.m_properties)
    {
        if (property.m_name == name)
        {
            return &property;
        }
    }
    return nullptr;
}

} // namespace

TEST_CASE("TypeBuilder: enumerate, read and write the properties of a registered type")
{
    TypeRegistry registry;
    RegisterAll(registry);

    const TypeInfo* const type = registry.FindByName("Light");
    REQUIRE(type != nullptr);
    CHECK(type->m_kind == TypeKind::Struct);
    CHECK(type->m_version == 2u);
    CHECK(type->m_size == sizeof(Light));

    const std::vector<std::string> names{"Enabled", "Kind", "Position", "Lumens", "Tags", "Watts"};
    const std::vector<std::string> types{"Bool", "Kind", "DVec3", "Float", "Array<String>", "Float"};
    REQUIRE(type->m_properties.size() == names.size());
    for (std::size_t i = 0; i < names.size(); ++i)
    {
        const PropertyInfo& property = type->m_properties[i];
        CHECK(property.m_name == names[i]);
        CHECK(property.m_nameHash == Fnv1a64::Hash(names[i]));
        CHECK(property.m_type->m_name == types[i]);
        CHECK(property.m_isDeprecated == (names[i] == "Watts"));
    }

    Light light;
    CHECK(*PropertyAccess::TryGet<float>(*FindProperty(*type, "Lumens"), &light) == 100.0f);
    *PropertyAccess::TryGet<float>(*FindProperty(*type, "Lumens"), &light) = 800.0f;
    CHECK(light.GetLumens() == 800.0f);

    *PropertyAccess::TryGet<bool>(*FindProperty(*type, "Enabled"), &light) = true;
    CHECK(light.m_isEnabled);
    *PropertyAccess::TryGet<Kind>(*FindProperty(*type, "Kind"), &light) = Kind::Spot;
    CHECK(*PropertyAccess::TryGet<Kind>(*FindProperty(*type, "Kind"), &light) == Kind::Spot);

    // Type-erased, as an editor would do it: three doubles, then an array of strings.
    const PropertyInfo& position = *FindProperty(*type, "Position");
    auto* const scalars = static_cast<double*>(position.GetPointer(static_cast<void*>(&light)));
    scalars[1] = 2.5;
    CHECK(PropertyAccess::TryGet<glm::dvec3>(position, &light)->y == 2.5);

    const PropertyInfo& tags = *FindProperty(*type, "Tags");
    void* const array = tags.GetPointer(static_cast<void*>(&light));
    tags.m_type->m_array.m_resize(array, 1);
    *static_cast<std::string*>(tags.m_type->m_array.m_getElement(array, 0)) = "key";
    CHECK(PropertyAccess::TryGet<std::vector<std::string>>(tags, &light)->front() == "key");
}

TEST_CASE("TypeBuilder: metadata and upgrade function")
{
    TypeRegistry registry;
    RegisterAll(registry);
    const TypeInfo* const type = registry.Find<Light>();
    REQUIRE(type != nullptr);

    CHECK(std::get<std::string>(type->m_metadata.at("Category")) == "Lighting");
    const Metadata& metadata = FindProperty(*type, "Lumens")->m_metadata;
    CHECK(std::get<double>(metadata.at("Min")) == 0.0);
    CHECK(std::get<std::string>(metadata.at("Unit")) == "lm");
    CHECK(std::get<std::int64_t>(metadata.at("Step")) == 10);
    CHECK(std::get<bool>(metadata.at("Slider")));

    REQUIRE(type->m_upgrade != nullptr);
    Light light;
    *PropertyAccess::TryGet<float>(*FindProperty(*type, "Watts"), &light) = 2.0f;
    type->m_upgrade(&light, 1);
    CHECK(light.GetLumens() == 1366.0f);
}

TEST_CASE("TypeBuilder: a type may contain a std::vector of itself")
{
    TypeRegistry registry;
    TypeBuilder<Node>(registry, "Node").Property<&Node::m_children>("Children");

    const TypeInfo* const node = registry.Find<Node>();
    REQUIRE(node != nullptr);
    CHECK(node->m_properties[0].m_type->m_name == "Array<Node>");
    CHECK(node->m_properties[0].m_type->m_elementType == node);
    CHECK(node->m_upgrade == nullptr);
    CHECK(node->m_version == 1u);
}

TEST_CASE("TypeBuilder: unregistered property types and repeated names are refused")
{
    TypeRegistry registry;
    const ScopedAssertRecorder asserts;
    TypeBuilder<Holder>(registry, "Holder")
        .Property<&Holder::m_unknown>("Unknown")
        .Property<&Holder::m_first>("Value")
        .Property<&Holder::m_second>("Value");

    CHECK(asserts.GetCount() == 2u);
    const TypeInfo* const holder = registry.Find<Holder>();
    REQUIRE(holder != nullptr);
    REQUIRE(holder->m_properties.size() == 1u);
    Holder object;
    CHECK(holder->m_properties[0].GetPointer(static_cast<void*>(&object)) == &object.m_first);
}
