#include "SerializationFixture.h"

#include <RealityEngine/Scene/NameComponent.h>
#include <RealityEngine/Serialization/SceneFragment.h>
#include <RealityEngine/Serialization/SceneFragments.h>
#include <RealityEngine/Serialization/UnknownDataComponent.h>
#include <RealityEngine/Transform/HierarchyComponent.h>
#include <RealityEngine/Transform/SiblingOrder.h>
#include <RealityEngine/Transform/TagNames.h>

using namespace reality;
using namespace reality::engine;

TEST_CASE("Fragment: a subtree that is destroyed and restored is saved with the same bytes")
{
    SerializationTypes types;
    SceneWorld scene(types);
    const Entity first = scene.Add();
    const Entity removed = scene.Add();
    const Entity last = scene.Add();
    const Entity childA = scene.Add({}, removed);
    const Entity childB = scene.Add({}, removed);
    const Entity childC = scene.Add({}, removed);
    scene.world.GetRegistry().emplace<NameComponent>(removed, "Crate");
    scene.world.GetRegistry().emplace<LinkComponent>(childB).m_target = scene.Reference(last);
    static_cast<void>(SiblingOrder::Move(scene.world, scene.ids, childC, removed, childA));
    static_cast<void>(SiblingOrder::Move(scene.world, scene.ids, last, kNullEntity, first));
    const std::vector<std::byte> before = scene.Write(scene.Save());

    SceneFragments fragments(scene.Context());
    SceneFragment fragment;
    const std::vector<Entity> selection{childA, first, removed, childC};
    REQUIRE(fragments.Capture(selection, fragment).IsSuccess());
    CHECK(fragment.m_places.size() == 2);
    scene.world.Destroy(first);
    scene.world.Destroy(removed);
    REQUIRE(fragments.Restore(fragment).IsSuccess());
    CHECK(scene.Write(scene.Save()) == before);
    CHECK(fragments.Restore(fragment).m_result == SceneResult::DuplicateId);
}

TEST_CASE("Fragment: a copy goes after its original and points to the copies, also from unknown components")
{
    SerializationTypes types;
    SceneWorld original(types);
    const Entity root = original.Add();
    const Entity child = original.Add({}, root);
    const Entity other = original.Add();
    auto& link = original.world.GetRegistry().emplace<LinkComponent>(root);
    link.m_target = original.Reference(child);
    link.m_others = {original.Reference(other)};
    SceneData data = original.Save();
    data.m_components.front().m_type = "GoneComponent";

    SceneWorld scene(types);
    REQUIRE(scene.Load(data) == SceneResult::Success);
    const Entity loaded = scene.ids.Find(original.ids.Get(root));
    SceneFragments fragments(scene.Context());
    SceneFragment fragment;
    REQUIRE(fragments.Capture({&loaded, 1}, fragment).IsSuccess());
    std::vector<Entity> copies;
    REQUIRE(fragments.Duplicate(fragment, copies).IsSuccess());
    REQUIRE(copies.size() == 1);
    CHECK(SiblingOrder::GetNext(scene.world, scene.ids, loaded) == copies.front());

    // Registered again, it is an ordinary component.
    SceneData saved = scene.Save();
    REQUIRE(saved.m_components.size() == 1);
    saved.m_components.front().m_type = "LinkComponent";
    SceneWorld again(types);
    REQUIRE(again.Load(saved) == SceneResult::Success);
    const Entity copy = again.ids.Find(scene.ids.Get(copies.front()));
    const LinkComponent& read = again.Get<LinkComponent>(copy);
    CHECK(again.ids.Find(read.m_target.m_id)
          == again.Get<HierarchyComponent>(copy).GetFirstChild());
    CHECK(read.m_others.front().m_id == original.ids.Get(other));
}

TEST_CASE("Names of entities and tags: round trip, and a tag without name is its hash")
{
    SerializationTypes types;
    SceneWorld original(types);
    const Entity entity = original.Add();
    original.world.GetRegistry().emplace<NameComponent>(entity, "Main camera");
    SceneData data;
    REQUIRE(ReadScene(types, original.Write(original.Save()), data).IsSuccess());
    SceneWorld loaded(types);
    REQUIRE(loaded.Load(data) == SceneResult::Success);
    CHECK(loaded.Get<NameComponent>(loaded.ids.Find(original.ids.Get(entity))).m_name == "Main camera");
    const core::AssetId prefab = core::AssetId::FromPath("Camera.rprefab");
    loaded.prefabs.Set(prefab, original.SavePrefab(entity));
    CHECK(loaded.Get<NameComponent>(loaded.Instantiate(prefab)).m_name == "Main camera");

    TagNames names;
    names.Read("Player\r\n\nEnemy\n");
    CHECK(names.Write() == "Enemy\nPlayer\n");
    CHECK(names.GetText(Tag::FromName("Player")) == "Player");
    CHECK(names.GetText(Tag{0xABC}) == "0x0000000000000ABC");
}
