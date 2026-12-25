#include "EditedSceneFixture.h"

#include <RealityCore/CVar/CVar.h>
#include <RealityCore/CVar/CVarRegistry.h>
#include <RealityEditor/Assets/AssetCatalogEntry.h>
#include <RealityEditor/Assets/AssetPicker.h>
#include <RealityEditor/Commands/SceneEditState.h>
#include <RealityEditor/Properties/CVarPropertySource.h>
#include <RealityEditor/Properties/EulerAngles.h>
#include <RealityEditorUI/Widgets/EditResult.h>
#include <RealityEngine/RenderBridge/MeshComponent.h>
#include <RealityEngine/RenderBridge/SelectedComponent.h>

#include <glm/gtc/quaternion.hpp>

#include <limits>

using namespace reality;
using namespace reality::engine;
using namespace reality::editor;

TEST_CASE_FIXTURE(EditedSceneFixture, "Properties: ten entities are edited together and undone at once")
{
    SceneEditState state(*this);
    std::vector<Entity> entities;
    std::vector<PropertyObject> objects;
    for (int i = 0; i < 10; ++i)
    {
        entities.push_back(scene.Add({.m_position = {static_cast<double>(i), 1.0, 2.0}}));
        scene.world.GetRegistry().emplace<LinkComponent>(entities.back()).m_value = static_cast<float>(i);
        objects.push_back(Object(entities.back()));
    }
    const PropertyHandle position(state.GetSource("TransformComponent"), objects, {"TransformComponent", "Local.Position"});

    PropertyReading reading = position.Read();
    CHECK(reading.m_mixedComponents == 1); // Only x differs.

    // Only y is written: every entity keeps its x.
    reading.m_value.Get<glm::dvec3>()->y = 5.0;
    PropertyEditSession& session = state.GetSession();
    session.Apply(position, {.started = true, .changed = true, .changedComponents = 2}, reading.m_value);
    CHECK(session.IsEditing(position));
    state.EndFrame();
    // The field is no longer drawn: the edit closes by itself.
    state.EndFrame();
    CHECK_FALSE(session.IsEditing());
    CHECK(scene.world.GetTransforms().GetWorld(entities[7]).m_position == glm::dvec3(7.0, 5.0, 2.0));
    CHECK(state.GetHistory().GetUndoLabel() == "Edit Position");
    CHECK(state.Undo());
    CHECK_FALSE(state.GetHistory().CanUndo());
    CHECK(scene.world.GetTransforms().GetWorld(entities[7]).m_position == glm::dvec3(7.0, 1.0, 2.0));

    const PropertyHandle value(state.GetSource("LinkComponent"), objects, {"LinkComponent", "Value"});
    CHECK(value.IsModified());
    CHECK(value.Read().IsMixed());
    CHECK(session.SetOnce(value, value.GetSource().ReadDefault(value.GetAddress())) == PropertyWriteResult::Success);
    CHECK_FALSE(value.IsModified());
    CHECK(state.Undo());
    CHECK(scene.Get<LinkComponent>(entities[3]).m_value == 3.0f);

    state.GetSelection().Select(Id(entities[2]));
    state.EndFrame();
    state.GetSelection().Select(Id(entities[4]));
    state.EndFrame();
    CHECK_FALSE(scene.world.GetRegistry().all_of<SelectedComponent>(entities[2]));
    CHECK(scene.world.GetRegistry().all_of<SelectedComponent>(entities[4]));
}

TEST_CASE_FIXTURE(EditedSceneFixture, "Properties: a handle finds the component again after it moves")
{
    SceneEditState state(*this);
    const Entity other = scene.Add();
    const Entity entity = scene.Add();
    scene.world.GetRegistry().emplace<LinkComponent>(other);
    scene.world.GetRegistry().emplace<LinkComponent>(entity).m_text = "before";
    const PropertyHandle text(state.GetSource("LinkComponent"), {Object(entity)}, {"LinkComponent", "Text"});

    scene.world.GetRegistry().remove<LinkComponent>(other);
    for (int i = 0; i < 2000; ++i)
    {
        scene.world.GetRegistry().emplace<LinkComponent>(scene.world.Create());
    }
    REQUIRE(text.Read().m_value);
    CHECK(*text.Read().m_value.Get<std::string>() == "before");
    PropertyValue value = text.Read().m_value;
    *value.Get<std::string>() = "after";
    CHECK(state.GetSession().SetOnce(text, value) == PropertyWriteResult::Success);
    CHECK(scene.Get<LinkComponent>(entity).m_text == "after");

    scene.world.Destroy(entity);
    CHECK_FALSE(text.Read().m_value);
}

TEST_CASE_FIXTURE(EditedSceneFixture, "Properties: the transform is written through the hierarchy, or not at all")
{
    SceneEditState state(*this);
    const Entity parent = scene.Add();
    const Entity child = scene.Add({.m_position = {0.0, 1.0, 0.0}}, parent);
    IPropertySource& source = state.GetSource("TransformComponent");
    const auto write = [&](Entity entity, const char* path, const auto& value) {
        PropertyValue copy = source.ReadDefault({"TransformComponent", path});
        using T = std::remove_cvref_t<decltype(value)>;
        REQUIRE(copy.Get<T>() != nullptr);
        *copy.Get<T>() = value;
        return source.Write(Object(entity), {"TransformComponent", path}, copy);
    };

    CHECK(write(parent, "Local.Position", glm::dvec3(3.0, 0.0, 0.0)) == PropertyWriteResult::Success);
    CHECK(scene.world.GetTransforms().GetWorld(child).m_position == glm::dvec3(3.0, 1.0, 0.0));
    CHECK(write(parent, "Local.Position", glm::dvec3(std::numeric_limits<double>::quiet_NaN()))
          == PropertyWriteResult::Rejected);
    CHECK(write(parent, "Local.Rotation", glm::dquat::wxyz(0.0, 0.0, 0.0, 0.0)) == PropertyWriteResult::Rejected);
    CHECK(write(parent, "Local.Rotation", glm::dquat::wxyz(2.0, 0.0, 0.0, 0.0)) == PropertyWriteResult::Success);
    CHECK(scene.Get<TransformComponent>(parent).GetLocal().m_rotation.w == 1.0);
    CHECK(write(parent, "Layer", std::uint8_t{40}) == PropertyWriteResult::Rejected);
    CHECK(write(parent, "Layer", std::uint8_t{4}) == PropertyWriteResult::Success);
    CHECK(scene.Get<TransformComponent>(parent).GetLayer() == 4);
    // A child cannot be less mobile than its parent.
    CHECK(write(child, "Mobility", Mobility::Static) == PropertyWriteResult::Rejected);
    CHECK(scene.Get<TransformComponent>(child).GetMobility() == Mobility::Movable);
}

TEST_CASE("Properties: the CVars are written in the Runtime layer, except those of startup")
{
    core::CVarRegistry registry;
    const core::CVar<std::int32_t> size("r.Test.Size", 2, "Texels.", core::CVarFlags::None, {.m_min = 1.0}, registry);
    const core::CVar<bool> startup("r.Test.Startup", false, "Once.", core::CVarFlags::StartupOnly, registry);
    CVarPropertySource source(registry);
    PropertyHandle handle(source, {PropertyObject{}}, {"r.Test.Size", ""});

    REQUIRE(handle.Describe());
    CHECK(handle.Describe().m_metadata->contains("Min"));
    PropertyValue value = handle.Read().m_value;
    *value.Get<std::int32_t>() = 8;
    CHECK(source.Write(PropertyObject{}, handle.GetAddress(), value) == PropertyWriteResult::Success);
    CHECK(size.Get() == 8);
    CHECK(handle.IsModified());
    CHECK(PropertyHandle(source, {PropertyObject{}}, {"r.Test.Startup", ""}).IsReadOnly());
    CHECK(source.Write(PropertyObject{}, {"r.Test.Startup", ""}, source.ReadDefault({"r.Test.Startup", ""}))
          == PropertyWriteResult::ReadOnly);
}

TEST_CASE("Properties: angles give their rotation back, also at the poles")
{
    for (const glm::dvec3 degrees : {glm::dvec3(30.0, 120.0, -45.0), glm::dvec3(90.0, 40.0, 0.0),
                                     glm::dvec3(-90.0, -10.0, 25.0), glm::dvec3(0.0, 180.0, 0.0)})
    {
        const glm::dquat rotation = EulerAngles::ToRotation(degrees);
        CHECK(EulerAngles::Represents(degrees, rotation));
        CHECK(EulerAngles::Represents(EulerAngles::FromRotation(rotation), rotation));
    }
}

TEST_CASE("AssetPicker: only a cooked asset of the type of the field can be assigned")
{
    AssetCatalogEntry mesh;
    mesh.m_id = core::AssetId::FromPath("A.rmesh");
    mesh.m_type = core::AssetType::Mesh;
    mesh.m_isCooked = true;
    const core::AssetId none{};
    CHECK(AssetPicker::CheckAssign(nullptr, core::AssetType::Mesh, none) == AssetAssignment::NothingSelected);
    CHECK(AssetPicker::CheckAssign(&mesh, core::AssetType::Material, none) == AssetAssignment::WrongType);
    CHECK(AssetPicker::CheckAssign(&mesh, core::AssetType::Mesh, none) == AssetAssignment::Possible);
    CHECK(AssetPicker::CheckAssign(&mesh, core::AssetType::Unknown, none) == AssetAssignment::Possible);
    CHECK(AssetPicker::CheckAssign(&mesh, core::AssetType::Mesh, mesh.m_id) == AssetAssignment::AlreadyAssigned);
    mesh.m_isCooked = false;
    CHECK(AssetPicker::CheckAssign(&mesh, core::AssetType::Mesh, none) == AssetAssignment::NotCooked);
}

TEST_CASE_FIXTURE(EditedSceneFixture, "AssetPicker: assigning and clearing a field are a step of undo each")
{
    SceneEditState state(*this);
    const Entity entity = scene.Add({});
    scene.world.GetRegistry().emplace<MeshComponent>(entity);
    const PropertyHandle mesh(state.GetSource("MeshComponent"), {Object(entity)}, {"MeshComponent", "Mesh"});
    const auto get = [&] { return scene.world.GetRegistry().get<MeshComponent>(entity).m_mesh; };
    const core::AssetId chosen = core::AssetId::FromPath("A.rmesh");
    // What the field returns of a button.
    const editorui::EditResult once{.started = true, .changed = true, .finished = true, .changedComponents = 0xFF};
    for (const core::AssetId value : {chosen, core::AssetId{}})
    {
        PropertyReading reading = mesh.Read();
        REQUIRE(reading.m_value);
        *reading.m_value.Get<core::AssetId>() = value;
        state.GetSession().Apply(mesh, once, reading.m_value);
        state.EndFrame();
        CHECK(get() == value);
    }
    CHECK(state.Undo());
    CHECK(get() == chosen);
    CHECK(state.Undo());
    CHECK(get() == core::AssetId{});
    CHECK(state.Redo());
    CHECK(get() == chosen);
}
