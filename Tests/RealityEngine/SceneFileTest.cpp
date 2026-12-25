#include "SerializationFixture.h"

#include <RealityCore/Hash/Fnv1a64.h>
#include <RealityCore/Reflection/PropertyPath.h>
#include <RealityCore/Reflection/PropertyTarget.h>
#include <RealityCore/Serialization/ArchiveSerializer.h>
#include <RealityCore/Serialization/ArchiveHeader.h>
#include <RealityEngine/Camera/CameraComponent.h>
#include <RealityEngine/RenderBridge/MeshComponent.h>
#include <RealityEngine/RenderBridge/SelectedComponent.h>
#include <RealityEngine/Transform/HierarchyComponent.h>
#include <RealityEngine/Transform/TagComponent.h>
#include <RealityEngine/Transform/TransformComponent.h>
#include <RealityEngine/Transform/WorldTransformComponent.h>

#include <array>
#include <cstring>
#include <limits>

using namespace reality;
using namespace reality::engine;

namespace
{

// Values that are exact in binary, so that the bytes are the same on every platform.
void BuildScene(SceneWorld& scene)
{
    core::WorldTransform local;
    local.m_position = {1.0e6 + 0.125, -2.0, 3.0};
    local.m_rotation = glm::dquat(0.5, 0.5, 0.5, 0.5);
    local.m_scale = {1.0, 2.0, 0.25};
    const Entity parent = scene.Add(local);
    scene.world.GetRegistry().emplace<CameraComponent>(parent).m_aperture = 2.5f;
    core::WorldTransform child;
    child.m_position = {0.0, 1.0, 0.0};
    const Entity first = scene.Add(child, parent);
    const Entity second = scene.Add({}, parent);
    const Entity grandchild = scene.Add({}, first);
    const Entity sky = scene.world.Create(); // Without a transform.
    scene.world.GetRegistry().emplace<TagComponent>(sky).Add(Tag::FromName("Sky"));
    scene.Get<TransformComponent>(second).SetLayer(5);

    auto& link = scene.world.GetRegistry().emplace<LinkComponent>(first);
    link.m_target = scene.Reference(sky);
    link.m_others = {scene.Reference(grandchild), {}, scene.Reference(parent)};
    link.m_text = "h\xC3\xA9llo";
    auto& mesh = scene.world.GetRegistry().emplace<MeshComponent>(grandchild);
    mesh.m_mesh = core::AssetId::FromPath("Props/Crate.rmesh");
    mesh.m_materials = {core::AssetId::FromPath("Props/Red.rmat"), {}};
    scene.world.GetRegistry().emplace<SelectedComponent>(grandchild); // Never saved.
}

} // namespace

TEST_CASE("The ids of the entities of prefabs never change")
{
    // Fnv1a64 of 1 and 2 as 8 little-endian bytes each.
    const std::array<std::byte, 16> bytes{std::byte{1}, {}, {}, {}, {}, {}, {}, {}, std::byte{2}};
    CHECK(SceneEntityId::Derive({1}, {2}).m_value == core::Fnv1a64::Hash(std::span<const std::byte>(bytes)));
    CHECK(SceneEntityId::Derive({1}, {2}).m_value == 0x7717980363C8E066ull);
    CHECK(SceneEntityId::Derive({1}, {2}) != SceneEntityId::Derive({2}, {1}));
}

TEST_CASE("SceneEntityIds gives ids that do not repeat and forgets the dead")
{
    World world;
    SceneEntityIds ids(world, 7);
    const Entity first = world.Create();
    const Entity second = world.Create();
    CHECK(ids.Get(first).m_value == 0);
    const SceneEntityId id = ids.GetOrCreate(first);
    CHECK(id.m_value != 0);
    CHECK(ids.GetOrCreate(first) == id);
    CHECK(ids.Find(id) == first);
    CHECK_FALSE(ids.Assign(second, id));
    world.Destroy(first);
    CHECK(ids.Find(id) == kNullEntity);
    CHECK(ids.Assign(second, id));
    CHECK(ids.Find(id) == second);
}

TEST_CASE("A scene saved, loaded and saved again is identical")
{
    SerializationTypes types;
    SceneWorld original(types);
    BuildScene(original);
    const SceneData data = original.Save();
    const std::vector<std::byte> file = original.Write(data);
    REQUIRE_FALSE(file.empty());
    CHECK(original.Write(original.Save()) == file);
    CHECK(data.m_entities.size() == 5);
    CHECK(data.m_dependencies.size() == 2);

    SceneData read;
    REQUIRE(ReadScene(types, file, read).m_result == SceneResult::Success);
    CHECK(read.m_dependencies.empty());

    SceneWorld loaded(types, 99);
    std::vector<Entity> roots;
    REQUIRE(SceneLoader(loaded.Context()).Load(read, &roots).m_result == SceneResult::Success);
    CHECK(roots.size() == 2);
    CHECK(loaded.CountEntities() == 5);
    CHECK(loaded.Write(loaded.Save()) == file);

    // The same entities, components and links.
    loaded.world.GetTransforms().Update();
    original.world.GetTransforms().Update();
    for (const SceneEntityData& entity : data.m_entities)
    {
        const Entity before = original.ids.Find(entity.m_id);
        const Entity after = loaded.ids.Find(entity.m_id);
        REQUIRE(after != kNullEntity);
        if (entity.m_hasTransform)
        {
            const auto& a = original.Get<WorldTransformComponent>(before).Get();
            const auto& b = loaded.Get<WorldTransformComponent>(after).Get();
            CHECK(a.m_position == b.m_position);
            CHECK(a.m_rotation == b.m_rotation);
            CHECK(a.m_scale == b.m_scale);
            CHECK(loaded.Get<TransformComponent>(after).GetLayer() == original.Get<TransformComponent>(before).GetLayer());
        }
        const auto* const link = original.world.GetRegistry().try_get<LinkComponent>(before);
        if (link != nullptr)
        {
            const auto& other = loaded.Get<LinkComponent>(after);
            CHECK(other.m_target == link->m_target);
            CHECK(other.m_others == link->m_others);
            CHECK(other.m_text == link->m_text);
            CHECK(loaded.ids.Find(other.m_target.m_id) != kNullEntity);
            CHECK(loaded.world.GetRegistry().all_of<TagComponent>(loaded.ids.Find(other.m_target.m_id)));
        }
    }
    CHECK(loaded.world.GetRegistry().view<SelectedComponent>().size() == 0);
}

TEST_CASE("The order of creation does not change the file")
{
    SerializationTypes types;
    const auto build = [&types](bool isReversed)
    {
        SceneWorld scene(types);
        std::vector<Entity> entities{scene.world.Create(), scene.world.Create(), scene.world.Create()};
        for (std::size_t index = 0; index < entities.size(); ++index)
        {
            const std::size_t at = isReversed ? entities.size() - 1 - index : index;
            scene.ids.Assign(entities[at], {100 + at});
        }
        return scene.Write(scene.Save());
    };
    CHECK(build(false) == build(true));
}

TEST_CASE("The bytes of a scene are the same on every platform")
{
    SerializationTypes types;
    SceneWorld scene(types);
    const Entity entity = scene.Add({.m_position = {1.0, 2.0, 3.0}});
    scene.ids.Assign(entity, {42});
    scene.world.GetRegistry().emplace<MarkComponent>(entity).m_number = -3;
    const std::vector<std::byte> file = scene.Write(scene.Save());
    CHECK(file.size() == 1940);
    CHECK(core::Fnv1a64::Hash(std::span<const std::byte>(file)) == 14137720197154798882ull);
}

TEST_CASE("Loading a scene twice is rejected and changes nothing")
{
    SerializationTypes types;
    SceneWorld scene(types);
    BuildScene(scene);
    const SceneData data = scene.Save();
    const std::size_t count = scene.CountEntities();
    CHECK(scene.Load(data) == SceneResult::DuplicateId);
    CHECK(scene.CountEntities() == count);
}

TEST_CASE("Invalid transforms are rejected and the World stays as it was")
{
    SerializationTypes types;
    SceneWorld original(types);
    const Entity parent = original.Add();
    original.Add({}, parent);
    const SceneData data = original.Save();

    const auto check = [&types, &data](const char* property, const auto& value)
    {
        SceneData broken = data;
        const core::PropertyTarget target = core::PropertyPath::Find(
            *types.types.Find<TransformComponent>(), &broken.m_entities[1].m_transform, property);
        REQUIRE(target.m_value != nullptr);
        std::memcpy(target.m_value, &value, sizeof(value));
        SceneWorld loaded(types);
        CHECK(loaded.Load(broken) == SceneResult::InvalidTransform);
        CHECK(loaded.CountEntities() == 0);
    };
    check("Local.Rotation", glm::dquat(2.0, 0.0, 0.0, 0.0));
    check("Local.Position", glm::dvec3(std::numeric_limits<double>::infinity(), 0.0, 0.0));
    check("Layer", std::uint8_t{32});
    check("Mobility", Mobility::Static); // Less mobile than its parent.
}

TEST_CASE("Unregistered components are kept with one warning for each type")
{
    SerializationTypes types;
    SceneWorld original(types);
    for (int index = 0; index < 3; ++index)
    {
        original.world.GetRegistry().emplace<MarkComponent>(original.Add());
    }
    SceneData data = original.Save();
    data.m_components.front().m_type = "GoneComponent";
    SceneWorld loaded(types);
    CHECK(loaded.Load(data) == SceneResult::Success);
    CHECK(loaded.CountEntities() == 3);
    CHECK(types.CountLog("GoneComponent") == 1);
    // Saved as they were.
    const SceneData saved = loaded.Save();
    CHECK(loaded.Write(saved) == loaded.Write(data));
}

TEST_CASE("Text that is not UTF-8 cannot be saved")
{
    SerializationTypes types;
    SceneWorld scene(types);
    scene.world.GetRegistry().emplace<LinkComponent>(scene.Add()).m_text = "\xFF";
    SceneData data;
    const SceneError error = SceneSaver(scene.Context()).Save(data);
    CHECK(error.m_result == SceneResult::InvalidValue);
    CHECK(error.m_component == "LinkComponent");
    CHECK(data.m_entities.empty());
}

TEST_CASE("Tags of a file are loaded sorted and without repetitions")
{
    SerializationTypes types;
    SceneWorld original(types);
    TagComponent& tags = original.world.GetRegistry().emplace<TagComponent>(original.world.Create());
    tags.Add({5});
    tags.Add({9});
    SceneData data = original.Save();
    // Writes around the component, as a damaged file would.
    std::vector<TagComponent> broken(1);
    auto& values = *static_cast<std::vector<Tag>*>(core::PropertyPath::Find(
        *types.types.Find<TagComponent>(), &broken[0], "Tags").m_value);
    values = {{9}, {5}, {9}};
    const auto archive = core::ArchiveSerializer(types.types).Write(
        *types.components.Find("TagComponent")->m_arrayType, &broken);
    data.m_components.front().m_components.resize(archive.size());
    std::memcpy(data.m_components.front().m_components.data(), archive.data(), archive.size());

    SceneWorld loaded(types);
    REQUIRE(loaded.Load(data) == SceneResult::Success);
    const auto view = loaded.world.GetRegistry().view<TagComponent>();
    const TagComponent& read = view.get<TagComponent>(view.front());
    REQUIRE(read.GetTags().size() == 2);
    CHECK(read.GetTags()[0].m_value == 5);
}

TEST_CASE("Data that breaks the rules of SceneData is an invalid file")
{
    SerializationTypes types;
    SceneWorld original(types);
    BuildScene(original);
    const SceneData data = original.Save();

    const auto check = [&types, &original, &data](auto&& damage)
    {
        SceneData broken = data;
        damage(broken);
        SceneData read;
        CHECK(ReadScene(types, original.Write(broken), read).m_result == SceneResult::InvalidFile);
        CHECK(read.m_entities.empty());
        SceneWorld loaded(types);
        CHECK(loaded.Load(broken) == SceneResult::InvalidFile);
        CHECK(loaded.CountEntities() == 0);
    };
    check([](SceneData& d) { d.m_entities[1].m_id = d.m_entities[0].m_id; });
    check([](SceneData& d) { d.m_entities[0].m_id = {}; });
    check([](SceneData& d) { d.m_entities[0].m_instance = 0; });
    check(
        [](SceneData& d)
        {
            for (SceneEntityData& entity : d.m_entities)
            {
                if (entity.m_parent.m_value != 0)
                {
                    entity.m_parent = {12345};
                    break;
                }
            }
        });
    check([](SceneData& d) { d.m_components[0].m_entities[0] = 1000; });
    check([](SceneData& d) { d.m_components[0].m_type = "zzz"; });
    check([](SceneData& d) { d.m_instances.push_back({core::AssetId{1}, {}}); });
}

TEST_CASE("A damaged component archive is an invalid file")
{
    SerializationTypes types;
    SceneWorld original(types);
    BuildScene(original);
    SceneData data = original.Save();
    data.m_components.back().m_components.back() ^= 0xFF;
    SceneWorld loaded(types);
    CHECK(loaded.Load(data) == SceneResult::InvalidFile);
    CHECK(loaded.CountEntities() == 0);
}

TEST_CASE("Data of a newer version is reported as such")
{
    SerializationTypes types;
    SceneWorld original(types);
    original.world.GetRegistry().emplace<MarkComponent>(original.Add()).m_number = 4;

    // A program where the component has a newer version.
    core::TypeRegistry newer;
    ComponentRegistry components;
    EngineTypes::Register(newer);
    core::TypeBuilder<MarkComponent>(newer, "MarkComponent", 2).Property<&MarkComponent::m_number>("Number");
    components.Register<MarkComponent>(newer);
    newer.Freeze();
    SceneWorld source(types);
    SceneContext context{source.world, source.ids, components, newer, source.prefabs};
    source.world.GetRegistry().emplace<MarkComponent>(source.Add()).m_number = 4;
    SceneData data;
    REQUIRE(SceneSaver(context).Save(data).IsSuccess());

    SceneWorld loaded(types);
    CHECK(loaded.Load(data) == SceneResult::NewerVersion);
    CHECK(loaded.CountEntities() == 0);
}

TEST_CASE("Every damaged or cut file is rejected or read, never more")
{
    SerializationTypes types;
    SceneWorld original(types);
    BuildScene(original);
    const std::vector<std::byte> file = original.Write(original.Save());
    for (std::size_t size = 0; size < file.size(); size += 7)
    {
        core::AssetBuffer buffer = core::AssetBuffer::Allocate(size == 0 ? 1 : size);
        std::memcpy(buffer.GetBytes().data(), file.data(), size);
        core::SceneView view;
        CHECK(core::SceneView::Open(buffer.GetBytes().first(size), view) != core::AssetReadResult::Success);
    }
    // Damage inside of the archive with the hashes right is what an attacker would do.
    core::AssetBuffer buffer = core::AssetBuffer::Allocate(file.size());
    std::ranges::copy(file, buffer.GetBytes().begin());
    core::SceneView view;
    REQUIRE(core::SceneView::Open(buffer.GetBytes(), view) == core::AssetReadResult::Success);
    const std::vector<std::byte> archive(view.GetArchive().begin(), view.GetArchive().end());
    for (std::size_t offset = sizeof(core::ArchiveHeader); offset < archive.size(); offset += 3)
    {
        std::vector<std::byte> damaged = archive;
        damaged[offset] ^= std::byte{0x5A};
        core::ArchiveHeader header;
        std::memcpy(&header, damaged.data(), sizeof(header));
        header.m_contentHash = core::Fnv1a64::Hash(std::span<const std::byte>(damaged).subspan(sizeof(header)));
        std::memcpy(damaged.data(), &header, sizeof(header));
        SceneData data;
        if (SceneSerializer(types.types).Read(damaged, core::AssetType::Scene, data).IsSuccess())
        {
            SceneWorld loaded(types);
            if (loaded.Load(data) != SceneResult::Success)
            {
                CHECK(loaded.CountEntities() == 0);
            }
        }
    }
}
