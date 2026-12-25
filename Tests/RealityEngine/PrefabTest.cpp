#include "SerializationFixture.h"

#include <RealityEngine/RenderBridge/MeshComponent.h>
#include <RealityEngine/Serialization/PrefabInstanceComponent.h>
#include <RealityEngine/Serialization/PrefabLinks.h>
#include <RealityEngine/Serialization/PrefabMemberComponent.h>
#include <RealityEngine/Serialization/SceneFragment.h>
#include <RealityEngine/Serialization/SceneFragments.h>
#include <RealityEngine/Transform/HierarchyComponent.h>
#include <RealityEngine/Transform/TransformComponent.h>

using namespace reality;
using namespace reality::engine;

namespace
{

const core::AssetId kBox = core::AssetId::FromPath("Box.rprefab");
const core::AssetId kPair = core::AssetId::FromPath("Pair.rprefab");

// A prefab of three entities: a root that refers to its lid, the lid and a handle on the lid.
SceneData MakeBox(SerializationTypes& types)
{
    SceneWorld scene(types, 10);
    const Entity root = scene.Add();
    const Entity lid = scene.Add({.m_position = {0.0, 1.0, 0.0}}, root);
    const Entity handle = scene.Add({.m_position = {0.0, 0.5, 0.0}}, lid);
    scene.world.GetRegistry().emplace<LinkComponent>(root).m_target = scene.Reference(lid);
    scene.world.GetRegistry().emplace<MeshComponent>(lid).m_mesh = core::AssetId::FromPath("Lid.rmesh");
    scene.world.GetRegistry().emplace<MarkComponent>(handle).m_number = 1;
    return scene.SavePrefab(root);
}

// The entities of the box, found by their position in the prefab.
struct Box
{
    Box(SceneWorld& scene, Entity instance)
        : root(instance)
        , lid(scene.Get<HierarchyComponent>(instance).GetFirstChild())
        , handle(scene.Get<HierarchyComponent>(lid).GetFirstChild())
    {
    }

    Entity root;
    Entity lid;
    Entity handle;
};

// Saves, loads into another world with the same prefabs, and checks that saving again gives the same bytes.
void CheckRoundTrip(SceneWorld& scene, SceneWorld& loaded)
{
    const std::vector<std::byte> file = scene.Write(scene.Save());
    SceneData data;
    REQUIRE(ReadScene(scene.types, file, data).m_result == SceneResult::Success);
    REQUIRE(loaded.Load(data) == SceneResult::Success);
    CHECK(loaded.Write(loaded.Save()) == file);
    CHECK(loaded.CountEntities() == scene.CountEntities());
}

const PrefabOverrideData* FindOverride(const SceneData& data, PrefabOverrideKind kind, std::string_view component,
                                       std::string_view property = {})
{
    for (const PrefabOverrideData& change : data.m_instances.front().m_overrides)
    {
        if (change.m_kind == kind && change.m_component == component && change.m_property == property)
        {
            return &change;
        }
    }
    return nullptr;
}

} // namespace

TEST_CASE("An instance without changes is stored as its prefab and nothing else")
{
    SerializationTypes types;
    SceneWorld scene(types);
    scene.prefabs.Set(kBox, MakeBox(types));
    const Entity root = scene.Instantiate(kBox, {.m_local = {.m_position = {5.0, 0.0, 0.0}}});
    const Box box(scene, root);
    CHECK(PrefabLinks::GetInstance(scene.world, box.handle) == root);
    CHECK(scene.CountEntities() == 3);

    // The references go to the entities of the instance.
    CHECK(scene.ids.Find(scene.Get<LinkComponent>(root).m_target.m_id) == box.lid);
    CHECK(scene.ids.Get(box.lid)
          == SceneEntityId::Derive(scene.ids.Get(root), scene.Get<PrefabMemberComponent>(box.lid).m_local));

    const SceneData data = scene.Save();
    CHECK(data.m_entities.size() == 1);
    CHECK(data.m_components.empty());
    REQUIRE(data.m_instances.size() == 1);
    CHECK(data.m_instances.front().m_overrides.empty());
    CHECK(data.m_dependencies == std::vector<core::AssetId>{kBox});

    SceneWorld loaded(types);
    loaded.prefabs.Set(kBox, MakeBox(types));
    CheckRoundTrip(scene, loaded);
}

TEST_CASE("Every kind of override is saved and applied")
{
    SerializationTypes types;
    SceneWorld scene(types);
    scene.prefabs.Set(kBox, MakeBox(types));
    const Entity outside = scene.Add();
    const Entity root = scene.Instantiate(kBox);
    Box box(scene, root);

    auto& registry = scene.world.GetRegistry();
    // Properties: of the transform, of a struct, of an array and a reference out of the instance.
    core::WorldTransform moved = scene.Get<TransformComponent>(box.lid).GetLocal();
    moved.m_position.x = 7.0;
    REQUIRE(scene.world.GetTransforms().SetLocal(box.lid, moved) == TransformResult::Success);
    scene.Get<TransformComponent>(box.lid).SetLayer(3);
    scene.Get<MeshComponent>(box.lid).m_mesh = core::AssetId::FromPath("Other.rmesh");
    scene.Get<MeshComponent>(box.lid).m_materials = {core::AssetId::FromPath("Gold.rmat")};
    scene.Get<LinkComponent>(root).m_target = scene.Reference(outside);
    // Components and entities.
    registry.emplace<MarkComponent>(root).m_number = 9;
    registry.remove<MarkComponent>(box.handle);
    // Added entities, with a reference into the instance.
    const Entity added = scene.Add({.m_position = {1.0, 0.0, 0.0}}, box.lid);
    registry.emplace<LinkComponent>(added).m_target = scene.Reference(box.handle);

    SceneData data = scene.Save();
    CHECK(FindOverride(data, PrefabOverrideKind::SetProperty, "TransformComponent", "Local.Position") != nullptr);
    CHECK(FindOverride(data, PrefabOverrideKind::SetProperty, "TransformComponent", "Layer") != nullptr);
    CHECK(FindOverride(data, PrefabOverrideKind::SetProperty, "MeshComponent", "Mesh.Value") != nullptr);
    CHECK(FindOverride(data, PrefabOverrideKind::SetProperty, "MeshComponent", "Materials") != nullptr);
    CHECK(FindOverride(data, PrefabOverrideKind::SetProperty, "LinkComponent", "Target.Id.Value") != nullptr);
    CHECK(FindOverride(data, PrefabOverrideKind::AddComponent, "MarkComponent") != nullptr);
    CHECK(FindOverride(data, PrefabOverrideKind::RemoveComponent, "MarkComponent") != nullptr);
    CHECK(data.m_instances.front().m_overrides.size() == 7);
    for (const char* asset : {"Box.rprefab", "Other.rmesh", "Gold.rmat"})
    {
        CHECK(std::ranges::binary_search(data.m_dependencies, core::AssetId::FromPath(asset)));
    }

    SceneWorld loaded(types);
    loaded.prefabs.Set(kBox, MakeBox(types));
    CheckRoundTrip(scene, loaded);
    const Entity loadedRoot = loaded.ids.Find(scene.ids.Get(root));
    const Box copy(loaded, loadedRoot);
    CHECK(loaded.Get<TransformComponent>(copy.lid).GetLocal().m_position.x == 7.0);
    CHECK(loaded.Get<TransformComponent>(copy.lid).GetLayer() == 3);
    CHECK(loaded.Get<MeshComponent>(copy.lid).m_materials.size() == 1);
    CHECK(loaded.ids.Find(loaded.Get<LinkComponent>(loadedRoot).m_target.m_id)
          == loaded.ids.Find(scene.ids.Get(outside)));
    CHECK(loaded.Get<MarkComponent>(loadedRoot).m_number == 9);
    CHECK_FALSE(loaded.world.GetRegistry().all_of<MarkComponent>(copy.handle));
    const Entity loadedAdded = loaded.ids.Find(scene.ids.Get(added));
    CHECK(loaded.Get<HierarchyComponent>(loadedAdded).GetParent() == copy.lid);
    CHECK(loaded.ids.Find(loaded.Get<LinkComponent>(loadedAdded).m_target.m_id) == copy.handle);

    // Removing an entity takes its descendants, and is one override.
    scene.world.Destroy(box.lid);
    data = scene.Save();
    CHECK(data.m_instances.front().m_overrides.size() == 3);
    CHECK(FindOverride(data, PrefabOverrideKind::RemoveEntity, "") != nullptr);
    SceneWorld removed(types);
    removed.prefabs.Set(kBox, MakeBox(types));
    CheckRoundTrip(scene, removed);
    CHECK(removed.CountEntities() == 2);
}

TEST_CASE("What is not overridden follows a prefab that is modified")
{
    SerializationTypes types;
    SceneWorld scene(types);
    scene.prefabs.Set(kBox, MakeBox(types));
    const Entity root = scene.Instantiate(kBox);
    const Box box(scene, root);
    scene.Get<MeshComponent>(box.lid).m_isVisible = false;
    scene.Get<MarkComponent>(box.handle).m_number = 5;
    const SceneData data = scene.Save();

    // The lid changes its mesh, and the handle disappears.
    SceneData modified = MakeBox(types);
    {
        SceneWorld editor(types);
        REQUIRE(editor.Load(modified) == SceneResult::Success);
        const Box prefab(editor, editor.ids.Find(modified.m_entities.front().m_id));
        editor.Get<MeshComponent>(prefab.lid).m_mesh = core::AssetId::FromPath("NewLid.rmesh");
        editor.world.Destroy(prefab.handle);
        modified = editor.SavePrefab(prefab.root);
    }
    SceneWorld loaded(types);
    loaded.prefabs.Set(kBox, modified);
    REQUIRE(loaded.Load(data) == SceneResult::Success);
    CHECK(loaded.CountEntities() == 2);
    const Entity lid = loaded.Get<HierarchyComponent>(loaded.ids.Find(scene.ids.Get(root))).GetFirstChild();
    CHECK(loaded.Get<MeshComponent>(lid).m_mesh == core::AssetId::FromPath("NewLid.rmesh"));
    CHECK_FALSE(loaded.Get<MeshComponent>(lid).m_isVisible);
    CHECK(types.CountLog("no longer in its prefab") == 1);
    // The override of what is gone is lost.
    CHECK(loaded.Save().m_instances.front().m_overrides.size() == 1);
}

TEST_CASE("Prefabs inside of prefabs keep their references and take overrides")
{
    SerializationTypes types;
    // A prefab with two boxes, the second one changed, and a reference into the first.
    SceneData pair;
    {
        SceneWorld editor(types, 20);
        editor.prefabs.Set(kBox, MakeBox(types));
        const Entity root = editor.Add();
        const Entity first = editor.Instantiate(kBox, {.m_parent = root});
        const Entity second = editor.Instantiate(kBox, {.m_parent = root});
        editor.Get<MarkComponent>(Box(editor, second).handle).m_number = 2;
        editor.world.GetRegistry().emplace<LinkComponent>(root).m_target = editor.Reference(Box(editor, first).lid);
        editor.Add({}, Box(editor, first).lid);
        pair = editor.SavePrefab(root);
    }
    CHECK(pair.m_instances.size() == 2);

    SceneWorld scene(types);
    scene.prefabs.Set(kBox, MakeBox(types));
    scene.prefabs.Set(kPair, pair);
    const Entity root = scene.Instantiate(kPair);
    const Entity other = scene.Instantiate(kPair);
    CHECK(scene.CountEntities() == 16);
    const Box first(scene, scene.Get<HierarchyComponent>(root).GetFirstChild());
    const Box second(scene, scene.Get<HierarchyComponent>(first.root).GetNextSibling());
    CHECK(scene.ids.Find(scene.Get<LinkComponent>(root).m_target.m_id) == first.lid);
    CHECK(scene.ids.Find(scene.Get<LinkComponent>(first.root).m_target.m_id) == first.lid);
    CHECK(scene.ids.Find(scene.Get<LinkComponent>(second.root).m_target.m_id) == second.lid);
    CHECK(scene.Get<MarkComponent>(second.handle).m_number == 2);
    // The whole is one instance for the scene.
    CHECK(PrefabLinks::GetInstance(scene.world, second.handle) == root);
    CHECK_FALSE(scene.world.GetRegistry().all_of<PrefabInstanceComponent>(second.root));
    CHECK(scene.ids.Find(scene.Get<LinkComponent>(other).m_target.m_id) != first.lid);

    scene.Get<MarkComponent>(second.handle).m_number = 3;
    const SceneData data = scene.Save();
    CHECK(data.m_entities.size() == 2);
    CHECK(data.m_instances.front().m_overrides.size() + data.m_instances.back().m_overrides.size() == 1);

    SceneWorld loaded(types);
    loaded.prefabs.Set(kBox, MakeBox(types));
    loaded.prefabs.Set(kPair, pair);
    CheckRoundTrip(scene, loaded);
}

TEST_CASE("A variant is a prefab that is an instance of another")
{
    SerializationTypes types;
    const core::AssetId variantId = core::AssetId::FromPath("Red.rprefab");
    SceneData variant;
    {
        SceneWorld editor(types, 30);
        editor.prefabs.Set(kBox, MakeBox(types));
        const Entity root = editor.Instantiate(kBox);
        editor.Get<MeshComponent>(Box(editor, root).lid).m_mesh = core::AssetId::FromPath("Red.rmesh");
        variant = editor.SavePrefab(root);
    }
    REQUIRE(variant.m_instances.size() == 1);
    CHECK(variant.m_instances.front().m_overrides.size() == 1);

    SceneWorld scene(types);
    scene.prefabs.Set(kBox, MakeBox(types));
    scene.prefabs.Set(variantId, variant);
    const Box box(scene, scene.Instantiate(variantId));
    CHECK(scene.Get<MeshComponent>(box.lid).m_mesh == core::AssetId::FromPath("Red.rmesh"));
    CHECK(scene.ids.Find(scene.Get<LinkComponent>(box.root).m_target.m_id) == box.lid);
    CHECK(scene.Save().m_instances.front().m_overrides.empty());
}

TEST_CASE("Changes that an instance cannot express are rejected until it is unpacked")
{
    SerializationTypes types;
    SceneWorld scene(types);
    scene.prefabs.Set(kBox, MakeBox(types));
    const Entity root = scene.Instantiate(kBox);
    const Box box(scene, root);
    SceneData data;

    SUBCASE("another parent")
    {
        REQUIRE(scene.world.GetTransforms().SetParent(box.handle, root) == TransformResult::Success);
    }
    SUBCASE("another order")
    {
        scene.Add({}, root);
        REQUIRE(scene.world.GetTransforms().SetParent(box.lid, kNullEntity) == TransformResult::Success);
        REQUIRE(scene.world.GetTransforms().SetParent(box.lid, root) == TransformResult::Success);
    }
    const SceneError error = SceneSaver(scene.Context()).Save(data);
    CHECK(error.m_result == SceneResult::UnsupportedPrefabChange);
    CHECK(error.m_entity.m_value != 0);
    CHECK(data.m_entities.empty());

    PrefabLinks::Unpack(scene.world, root);
    CHECK(PrefabLinks::GetInstance(scene.world, box.lid) == kNullEntity);
    data = scene.Save();
    CHECK(data.m_instances.empty());
    SceneWorld loaded(types);
    REQUIRE(loaded.Load(data) == SceneResult::Success);
    CHECK(loaded.Write(loaded.Save()) == scene.Write(data));
}

TEST_CASE("SavePrefab leaves out what is outside of it")
{
    SerializationTypes types;
    SceneWorld scene(types);
    const Entity outside = scene.Add();
    const Entity root = scene.Add({}, outside);
    const Entity child = scene.Add({}, root);
    auto& link = scene.world.GetRegistry().emplace<LinkComponent>(root);
    link.m_target = scene.Reference(outside);
    link.m_others = {scene.Reference(child)};
    const SceneData prefab = scene.SavePrefab(root);
    CHECK(prefab.m_entities.size() == 2);
    CHECK(prefab.m_entities.front().m_parent.m_value == 0);
    CHECK(types.CountLog("outside of the prefab") == 1);
    // The World does not change.
    CHECK(scene.Get<LinkComponent>(root).m_target.m_id.m_value != 0);

    scene.prefabs.Set(kBox, prefab);
    const Entity instance = scene.Instantiate(kBox);
    CHECK(scene.Get<LinkComponent>(instance).m_target.m_id.m_value == 0);
    CHECK(scene.ids.Find(scene.Get<LinkComponent>(instance).m_others.front().m_id)
          == scene.Get<HierarchyComponent>(instance).GetFirstChild());

    SceneData data;
    CHECK(SceneSaver(scene.Context()).SavePrefab(scene.world.Create(), data).m_result
          == SceneResult::InvalidPrefabRoot);
}

TEST_CASE("Instantiate fails without changing the World")
{
    SerializationTypes types;
    SceneWorld scene(types);
    Entity root = kNullEntity;
    CHECK(SceneLoader(scene.Context()).Instantiate(kBox, {}, root).m_result == SceneResult::PrefabNotReady);
    scene.prefabs.Set(kBox, MakeBox(types));
    const Entity parent = scene.world.Create(); // Without a transform.
    CHECK(SceneLoader(scene.Context()).Instantiate(kBox, {.m_parent = parent}, root).m_result
          == SceneResult::InvalidTransform);
    // The children are Movable, so the root cannot be Static under them: it is the other way around.
    CHECK(SceneLoader(scene.Context()).Instantiate(kBox, {.m_local = {.m_rotation = {2.0, 0.0, 0.0, 0.0}}}, root)
              .m_result
          == SceneResult::InvalidTransform);
    CHECK(root == kNullEntity);
    CHECK(scene.CountEntities() == 1);
}

TEST_CASE("The library loads prefabs and those inside of them")
{
    SerializationTypes types;
    SceneData pair;
    {
        SceneWorld editor(types, 20);
        editor.prefabs.Set(kBox, MakeBox(types));
        const Entity root = editor.Add();
        editor.Instantiate(kBox, {.m_parent = root});
        pair = editor.SavePrefab(root);
    }
    SceneWorld writer(types);
    types.source.Add({"Box.rprefab", core::AssetType::Prefab,
                      writer.Write(MakeBox(types), core::AssetType::Prefab), 0, {}});
    types.source.Add({"Pair.rprefab", core::AssetType::Prefab, writer.Write(pair, core::AssetType::Prefab), 0, {}});

    SceneWorld scene(types);
    CHECK(scene.prefabs.GetStatus(kPair) == core::AssetLoadStatus::Pending);
    CHECK(scene.prefabs.Find(kPair) == nullptr);
    REQUIRE(scene.Wait(kPair) == core::AssetLoadStatus::Ready);
    CHECK(scene.prefabs.GetStatus(kBox) == core::AssetLoadStatus::Ready);
    CHECK(scene.Instantiate(kPair) != kNullEntity);
    CHECK(scene.CountEntities() == 4);

    CHECK(scene.Wait(core::AssetId::FromPath("Missing.rprefab")) == core::AssetLoadStatus::Failed);
    Entity root = kNullEntity;
    CHECK(SceneLoader(scene.Context())
              .Instantiate(core::AssetId::FromPath("Missing.rprefab"), {}, root)
              .m_result
          == SceneResult::PrefabFailed);
}

TEST_CASE("A prefab that contains itself fails, and is logged once")
{
    SerializationTypes types;
    SceneWorld scene(types);
    const auto contains = [](core::AssetId inner)
    {
        SceneData data;
        SceneEntityData entity;
        entity.m_id = {1};
        entity.m_hasTransform = true;
        entity.m_instance = 0;
        data.m_entities.push_back(entity);
        data.m_instances.push_back({inner, {}});
        return data;
    };
    scene.prefabs.Set(kBox, contains(kPair));
    scene.prefabs.Set(kPair, contains(kBox));
    CHECK(scene.prefabs.GetStatus(kBox) == core::AssetLoadStatus::Failed);
    CHECK(scene.prefabs.GetStatus(kBox) == core::AssetLoadStatus::Failed);
    CHECK(types.CountLog("contains itself") == 1);
    Entity root = kNullEntity;
    CHECK(SceneLoader(scene.Context()).Instantiate(kBox, {}, root).m_result == SceneResult::PrefabFailed);
    CHECK(scene.CountEntities() == 0);

    // The same from files.
    types.source.Add({"Self.rprefab", core::AssetType::Prefab,
                      scene.Write(contains(core::AssetId::FromPath("Self.rprefab")), core::AssetType::Prefab), 0, {}});
    CHECK(scene.Wait(core::AssetId::FromPath("Self.rprefab")) == core::AssetLoadStatus::Failed);
}

TEST_CASE("Fragment: an instance is restored as it was and duplicated as another instance")
{
    SerializationTypes types;
    SceneWorld scene(types);
    scene.prefabs.Set(kBox, MakeBox(types));
    const Entity root = scene.Instantiate(kBox);
    scene.Get<MarkComponent>(Box(scene, root).handle).m_number = 2;
    // The override of a component that is no longer registered, after those of the prefab.
    SceneData data = scene.Save();
    PrefabOverrideData gone = data.m_instances.front().m_overrides.front();
    gone.m_component = "GoneComponent";
    data.m_instances.front().m_overrides = {gone};

    SceneWorld loaded(types);
    loaded.prefabs.Set(kBox, MakeBox(types));
    REQUIRE(loaded.Load(data) == SceneResult::Success);
    const std::vector<std::byte> before = loaded.Write(loaded.Save());
    CHECK(before == loaded.Write(data));

    const Entity instance = loaded.ids.Find(scene.ids.Get(root));
    SceneFragments fragments(loaded.Context());
    SceneFragment fragment;
    REQUIRE(fragments.Capture({&instance, 1}, fragment).IsSuccess());
    loaded.world.Destroy(instance);
    std::vector<Entity> roots;
    REQUIRE(fragments.Restore(fragment, &roots).IsSuccess());
    CHECK(loaded.Write(loaded.Save()) == before);

    std::vector<Entity> copies;
    REQUIRE(fragments.Duplicate(fragment, copies).IsSuccess());
    const Box copy(loaded, copies.front());
    CHECK(loaded.ids.Get(copy.lid)
          == SceneEntityId::Derive(loaded.ids.Get(copy.root), loaded.Get<PrefabMemberComponent>(copy.lid).m_local));
    CHECK(loaded.ids.Find(loaded.Get<LinkComponent>(copy.root).m_target.m_id) == copy.lid);
    const SceneData saved = loaded.Save();
    REQUIRE(saved.m_instances.size() == 2);
    CHECK(saved.m_instances.back().m_overrides.size() == 1);
}
