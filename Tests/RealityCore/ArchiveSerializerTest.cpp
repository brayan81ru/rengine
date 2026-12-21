#include <RealityCore/Math/Glm.h>
#include <RealityCore/Reflection/EnumBuilder.h>
#include <RealityCore/Reflection/TypeBuilder.h>
#include <RealityCore/Serialization/ArchiveSerializer.h>

#include "ArchiveImage.h"

#include <doctest/doctest.h>

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

using namespace reality::core;

namespace
{

enum class Shape : std::int16_t
{
    Point = 0,
    Spot = 7,
};

struct Node
{
    std::string m_name;
    std::vector<Node> m_children;
};

struct Scene
{
    bool m_isOn = false;
    std::int8_t m_small = 0;
    std::uint64_t m_big = 0;
    float m_single = 0.0f;
    double m_double = 0.0;
    std::string m_text;
    Shape m_shape = Shape::Point;
    glm::dvec3 m_position{0.0};
    glm::quat m_rotation{1.0f, 0.0f, 0.0f, 0.0f};
    std::vector<std::vector<std::int32_t>> m_grid;
    Node m_root;
    std::int32_t m_runtimeOnly = 0; // Not reflected.
};

struct Empty
{
};

struct Holder
{
    std::vector<Empty> m_items;
    Empty m_single;
};

struct Pixel
{
    std::int32_t m_value = 0;
};

void RegisterScene(TypeRegistry& registry)
{
    EnumBuilder<Shape>(registry, "Shape").Value("Point", Shape::Point).Value("Spot", Shape::Spot);
    TypeBuilder<Node>(registry, "Node").Property<&Node::m_name>("Name").Property<&Node::m_children>("Children");
    TypeBuilder<Scene>(registry, "Scene")
        .Property<&Scene::m_isOn>("IsOn")
        .Property<&Scene::m_small>("Small")
        .Property<&Scene::m_big>("Big")
        .Property<&Scene::m_single>("Single")
        .Property<&Scene::m_double>("Double")
        .Property<&Scene::m_text>("Text")
        .Property<&Scene::m_shape>("Shape")
        .Property<&Scene::m_position>("Position")
        .Property<&Scene::m_rotation>("Rotation")
        .Property<&Scene::m_grid>("Grid")
        .Property<&Scene::m_root>("Root");
}

Scene MakeScene()
{
    Scene scene;
    scene.m_isOn = true;
    scene.m_small = -5;
    scene.m_big = 0xFFFFFFFFFFFFFFFF;
    scene.m_single = 1.5f;
    scene.m_double = -1.0e300;
    scene.m_text = "l\xC3\xA1mpara";
    scene.m_shape = Shape::Spot;
    scene.m_position = glm::dvec3(1.0e9, -2.0, 0.25);
    scene.m_rotation = glm::quat(0.5f, 0.5f, -0.5f, 0.5f);
    scene.m_grid = {{1, 2, 3}, {}, {-4}};
    scene.m_root = Node{"root", {Node{"left", {}}, Node{"right", {Node{"leaf", {}}}}}};
    return scene;
}

Node MakeChain(std::size_t length)
{
    Node node{"end", {}};
    for (std::size_t index = 1; index < length; ++index)
    {
        Node parent{"n", {}};
        parent.m_children.push_back(std::move(node));
        node = std::move(parent);
    }
    return node;
}

} // namespace

TEST_CASE("ArchiveSerializer: round-trip of every kind of type")
{
    TypeRegistry registry;
    RegisterScene(registry);
    registry.Freeze();
    const ArchiveSerializer serializer(registry);

    const Scene original = MakeScene();
    const auto archive = serializer.Write(original);
    REQUIRE(archive.has_value());

    Scene loaded;
    loaded.m_runtimeOnly = 42;
    loaded.m_grid = {{9}};
    loaded.m_root.m_children.resize(5);
    REQUIRE(serializer.Read(*archive, loaded) == ArchiveReadResult::Success);

    CHECK(loaded.m_isOn);
    CHECK(loaded.m_small == -5);
    CHECK(loaded.m_big == original.m_big);
    CHECK(loaded.m_single == 1.5f);
    CHECK(loaded.m_double == original.m_double);
    CHECK(loaded.m_text == original.m_text);
    CHECK(loaded.m_shape == Shape::Spot);
    CHECK(loaded.m_position == original.m_position);
    CHECK(loaded.m_rotation == original.m_rotation);
    CHECK(loaded.m_grid == original.m_grid);
    REQUIRE(loaded.m_root.m_children.size() == 2);
    CHECK(loaded.m_root.m_children[1].m_children[0].m_name == "leaf");
    CHECK(loaded.m_runtimeOnly == 42);

    // Deterministic, also after loading.
    CHECK(serializer.Write(loaded) == archive);
}

TEST_CASE("ArchiveSerializer: the bytes follow the documented layout")
{
    TypeRegistry registry;
    TypeBuilder<Pixel>(registry, "Pixel", 3).Property<&Pixel::m_value>("Value");
    registry.Freeze();
    const ArchiveSerializer serializer(registry);

    ArchiveImage image;
    image.Scalar("Int32", TypeKind::Int32).Struct("Pixel", {{"Value", "Int32"}}, 3);
    image.Data().Write<std::int32_t>(-2);

    CHECK(serializer.Write(Pixel{-2}) == image.Build("Pixel"));
}

TEST_CASE("ArchiveSerializer: scalars, vectors and arrays can be roots")
{
    TypeRegistry registry;
    TypeBuilder<Scene> scene(registry, "Scene");
    const TypeInfo* const list = registry.Resolve<std::vector<float>>();
    registry.Freeze();
    const ArchiveSerializer serializer(registry);

    const std::vector<float> values{1.0f, 2.0f};
    const auto archive = serializer.Write(values);
    REQUIRE(archive.has_value());
    std::vector<float> loaded;
    CHECK(serializer.Read(*archive, loaded) == ArchiveReadResult::Success);
    CHECK(loaded == values);
    CHECK(serializer.Write(*list, &values) == *archive);
}

TEST_CASE("ArchiveSerializer: results for requests that cannot be served")
{
    TypeRegistry registry;
    RegisterScene(registry);
    registry.Freeze();
    const ArchiveSerializer serializer(registry);

    CHECK_FALSE(serializer.Write(Pixel{}).has_value());
    const auto archive = serializer.Write(MakeScene());
    REQUIRE(archive.has_value());

    Pixel pixel;
    CHECK(serializer.Read(*archive, pixel) == ArchiveReadResult::UnregisteredType);
    Node node;
    CHECK(serializer.Read(*archive, node) == ArchiveReadResult::WrongRootType);
    CHECK(serializer.Read({}, node) == ArchiveReadResult::NotAnArchive);

    std::vector<std::byte> other = *archive;
    other[0] = std::byte{'X'};
    CHECK(serializer.Read(other, node) == ArchiveReadResult::NotAnArchive);
    other = *archive;
    other[offsetof(ArchiveHeader, m_formatVersion)] = std::byte{2};
    CHECK(serializer.Read(other, node) == ArchiveReadResult::UnsupportedFormat);
    other = *archive;
    other.push_back(std::byte{0});
    CHECK(serializer.Read(other, node) == ArchiveReadResult::Corrupt);
}

TEST_CASE("ArchiveSerializer: refuses to write what it could not read")
{
    TypeRegistry registry;
    RegisterScene(registry);
    TypeBuilder<Empty>(registry, "Empty");
    TypeBuilder<Holder>(registry, "Holder")
        .Property<&Holder::m_items>("Items")
        .Property<&Holder::m_single>("Single");
    registry.Freeze();
    const ArchiveSerializer serializer(registry);

    CHECK_FALSE(serializer.Write(Node{"\xFF", {}}).has_value());

    // Each level of the tree is a struct and an array.
    const std::size_t deepest = ArchiveHeader::kMaxDepth / 2;
    const auto allowed = serializer.Write(MakeChain(deepest));
    REQUIRE(allowed.has_value());
    Node loaded;
    CHECK(serializer.Read(*allowed, loaded) == ArchiveReadResult::Success);
    CHECK_FALSE(serializer.Write(MakeChain(deepest + 1)).has_value());

    Holder holder;
    const auto empty = serializer.Write(holder);
    REQUIRE(empty.has_value());
    CHECK(serializer.Read(*empty, holder) == ArchiveReadResult::Success);
    holder.m_items.resize(3);
    CHECK_FALSE(serializer.Write(holder).has_value());
}
