#include "EditedSceneFixture.h"
#include "EditorUiFixture.h"

#include <RealityEditor/Commands/SceneEditState.h>
#include <RealityEditor/Hierarchy/HierarchyModel.h>
#include <RealityEditor/Hierarchy/HierarchyPanel.h>
#include <RealityEditor/Inspector/InspectorPanel.h>
#include <RealityEditor/Inspector/InspectorRegistry.h>
#include <RealityEditor/Inspector/StandardInspectors.h>
#include <RealityEditor/Picking/ScenePicker.h>
#include <RealityEditor/Scene/SceneOperations.h>
#include <RealityEditorUI/Commands/CommandRegistry.h>
#include <RealityEditorUI/Dialogs/DialogManager.h>
#include <RealityEngine/RenderBridge/MeshComponent.h>
#include <RealityEngine/RenderBridge/RenderMeshInfo.h>
#include <RealityEngine/Transform/TagNames.h>

#include <array>

using namespace reality;
using namespace reality::engine;
using namespace reality::editor;

namespace
{

// Every mesh is a box of one meter.
struct BoxScene : EditedSceneFixture
{
    RenderMeshInfo info{core::Aabb(glm::vec3(-0.5f), glm::vec3(0.5f)), {}};

    const RenderMeshInfo* FindMesh(core::AssetId) const override { return &info; }
};

} // namespace

TEST_CASE_FIXTURE(EditedSceneFixture, "Editing: every operation of the hierarchy is undone and done again")
{
    SceneEditState state(*this);
    SceneOperations operations(state);
    const std::vector<std::byte> first = scene.Write(scene.Save());

    const SceneEntityId cube = operations.Create(EntityTemplate::Cube);
    REQUIRE(cube.m_value != 0);
    CHECK(operations.Rename(cube, "Box"));
    const SceneEntityId child = operations.Create(EntityTemplate::PointLight, cube);
    REQUIRE(child.m_value != 0);
    const SceneEntityId camera = operations.Create(EntityTemplate::Camera);
    CHECK(operations.Duplicate(std::array{cube}));
    CHECK(operations.Move(std::array{camera}, cube, child) == TransformResult::Success);
    CHECK(operations.SetVisible(std::array{cube}, false));
    CHECK(operations.Delete(std::array{cube}));
    CHECK(scene.ids.Find(child) == kNullEntity);
    const std::vector<std::byte> last = scene.Write(scene.Save());

    while (state.Undo())
    {
    }
    CHECK(scene.Write(scene.Save()) == first);
    while (state.Redo())
    {
    }
    CHECK(scene.Write(scene.Save()) == last);
}

TEST_CASE_FIXTURE(EditedSceneFixture, "Hierarchy: only the open rows are listed, and a search shows the ancestors")
{
    SceneEditState state(*this);
    SceneOperations operations(state);
    const SceneEntityId parent = operations.Create(EntityTemplate::Empty);
    const Entity owner = scene.ids.Find(parent);
    for (int i = 0; i < 10000; ++i)
    {
        scene.Add({}, owner);
    }
    const SceneEntityId needle = operations.Create(EntityTemplate::Empty, parent);
    CHECK(operations.Rename(needle, "Needle"));

    HierarchyModel model;
    model.Update(*this);
    CHECK(model.GetRows().size() == 1);
    model.Reveal(*this, needle);
    model.Update(*this);
    CHECK(model.GetRows().size() == 10002);
    model.SetOpen(parent, false);
    model.SetFilter("needle");
    model.Update(*this);
    REQUIRE(model.GetRows().size() == 2);
    CHECK(model.GetRows()[0].m_id == parent);
    CHECK(model.GetRows()[1].m_id == needle);
    CHECK(model.GetRange(parent, needle).size() == 2);
}

TEST_CASE_FIXTURE(BoxScene, "Picking: the nearest visible mesh wins")
{
    SceneEditState state(*this);
    SceneOperations operations(state);
    const SceneEntityId near = operations.Create(EntityTemplate::Cube);
    const SceneEntityId far = operations.Create(EntityTemplate::Cube);
    REQUIRE(scene.world.GetTransforms().SetLocal(scene.ids.Find(far), {.m_position = {0.0, 0.0, -4.0}})
            == TransformResult::Success);

    ScenePicker picker(*this, nullptr);
    const ViewportRay ray{{0.0, 0.0, 5.0}, {0.0, 0.0, -1.0}};
    picker.Request(ray);
    CHECK(picker.Poll()->m_entity == near);
    CHECK(operations.SetVisible(std::array{near}, false));
    picker.Request(ray);
    CHECK(picker.Poll()->m_entity == far);
    picker.Request({{0.0, 3.0, 5.0}, {0.0, 0.0, -1.0}});
    CHECK(picker.Poll()->m_entity.m_value == 0);
}

TEST_CASE_FIXTURE(EditedSceneFixture, "Inspectors: showing every component of a selection changes nothing")
{
    EditorUiFixture ui;
    SceneEditState state(*this);
    SceneOperations operations(state);
    const SceneEntityId first = operations.Create(EntityTemplate::Cube);
    const SceneEntityId second = operations.Create(EntityTemplate::SpotLight, first);
    for (const SceneEntityId id : {first, second})
    {
        for (const ComponentType& type : types.components.GetAll())
        {
            const Entity entity = scene.ids.Find(id);
            if (type.m_getConst(scene.world.GetRegistry(), entity) == nullptr)
            {
                const std::shared_ptr<void> array = type.m_makeArray();
                type.m_arrayType->m_array.m_resize(array.get(), 1);
                type.m_set(scene.world.GetRegistry(), entity, type.m_arrayType->m_array.m_getElement(array.get(), 0));
            }
        }
    }
    scene.Get<LinkComponent>(scene.ids.Find(first)).m_others.resize(2);
    const std::vector<std::byte> before = scene.Write(scene.Save());
    const std::uint64_t history = state.GetHistory().GetStateId();

    InspectorRegistry registry;
    StandardInspectors::Register(registry);
    editorui::DialogManager dialogs;
    editorui::CommandRegistry commands;
    TagNames tags;
    InspectorPanel inspector(state, registry, dialogs, nullptr, &tags);
    HierarchyPanel hierarchy(state, commands);
    const auto draw = [&] {
        state.BeginFrame();
        ImGui::SetNextWindowSize(ImVec2(400.0f, 2000.0f));
        ImGui::Begin("Inspector");
        inspector.Draw();
        ImGui::End();
        ImGui::Begin("Explorer");
        hierarchy.Draw("Test");
        ImGui::End();
        state.EndFrame();
    };
    for (const auto& selection : {std::vector{first}, std::vector{second}, std::vector{first, second}})
    {
        state.GetSelection().Set(selection);
        ui.Frame(draw);
        ui.Frame(draw);
    }
    CHECK(scene.Write(scene.Save()) == before);
    CHECK(state.GetHistory().GetStateId() == history);
}
