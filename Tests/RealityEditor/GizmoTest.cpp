#include "EditedSceneFixture.h"
#include "EditorUiFixture.h"

#include <RealityEditor/Commands/SceneEditState.h>
#include <RealityEditor/Gizmos/GizmoDrag.h>
#include <RealityEditor/Gizmos/GizmoGeometry.h>
#include <RealityEditor/Gizmos/GizmoMath.h>
#include <RealityEditor/Gizmos/TransformGizmo.h>
#include <RealityEditor/Scene/SceneOperations.h>
#include <RealityEditor/Viewport/EditorCamera.h>
#include <RealityEditor/Viewport/ViewportProjection.h>
#include <RealityEditor/Viewport/ViewportToolFrame.h>
#include <RealityEngine/Transform/TransformComponent.h>

#include <glm/gtc/quaternion.hpp>

using namespace reality;
using namespace reality::engine;
using namespace reality::editor;

namespace
{

constexpr double kFar = 100000.0; // Meters from the origin.

} // namespace

TEST_CASE("Gizmo: a drag moves along the axis with millimeters 100 km away")
{
    const glm::dvec3 origin(kFar, 0.0, -kFar);
    EditorCamera camera;
    camera.SetPose(origin + glm::dvec3(0.0, 0.0, 10.0), 0.0, 0.0);
    const ViewportProjection projection(camera, ImVec2(0.0f, 0.0f), ImVec2(1280.0f, 720.0f));
    const GizmoFrame frame{.m_origin = origin};
    const GizmoGeometry geometry(projection, frame, GizmoTool::Translate, 1.0f);
    REQUIRE(geometry.GetAxes()[0].isVisible);
    const ImVec2 grab((geometry.GetOrigin().x + geometry.GetAxes()[0].end.x) * 0.5f, geometry.GetOrigin().y);
    const GizmoHandle handle = geometry.HitTest(grab);
    CHECK(handle == GizmoHandle{GizmoHandle::Kind::Axis, 0});

    GizmoDrag drag(projection, frame, handle, GizmoTool::Translate, grab);
    const std::optional<ImVec2> start = projection.ToScreen(origin);
    const std::optional<ImVec2> end = projection.ToScreen(origin + glm::dvec3(2.0, 0.0, 0.0));
    const ImVec2 mouse(grab.x + end->x - start->x, grab.y);
    const GizmoDelta& delta = drag.Update(projection, {}, mouse);
    CHECK(delta.m_translation.x == doctest::Approx(2.0).epsilon(0.001));
    CHECK(delta.m_translation.y == 0.0);
}

TEST_CASE("Gizmo: the local transform under a rotated and scaled parent, around a pivot")
{
    const core::WorldTransform parent{glm::dvec3(kFar, 0.0, 0.0),
                                      glm::angleAxis(glm::radians(90.0), glm::dvec3(0.0, 1.0, 0.0)),
                                      glm::dvec3(2.0, 1.0, 4.0)};
    const core::WorldTransform start{glm::dvec3(1.0, 0.0, 0.0), glm::dquat::wxyz(1.0, 0.0, 0.0, 0.0),
                                     glm::dvec3(-1.0, 1.0, 1.0)};
    const glm::dvec3 world = core::WorldTransform::Compose(parent, start).m_position;

    const auto moved =
        GizmoMath::Apply(start, parent, world, {.m_translation = glm::dvec3(0.001, 0.0, 0.0)}, 0.0);
    REQUIRE(moved);
    CHECK(glm::length(core::WorldTransform::Compose(parent, *moved).m_position - world - glm::dvec3(0.001, 0.0, 0.0))
          < 1e-9);
    CHECK(moved->m_scale == start.m_scale);

    const glm::dvec3 pivot = world - glm::dvec3(1.0, 0.0, 0.0);
    const auto turned = GizmoMath::Apply(start, parent, pivot, {.m_angle = 90.0}, 0.0);
    REQUIRE(turned);
    CHECK(glm::length(core::WorldTransform::Compose(parent, *turned).m_position - pivot - glm::dvec3(0.0, 0.0, -1.0))
          < 1e-9);

    // The snapping is of the scale, and the sign stays.
    const auto scaled = GizmoMath::Apply(start, parent, world, {.m_scale = glm::dvec3(1.33, 1.0, 1.0)}, 0.5);
    REQUIRE(scaled);
    CHECK(scaled->m_scale.x == -1.5);
    CHECK(scaled->m_position == start.m_position);

    core::WorldTransform flat = parent;
    flat.m_scale.y = 0.0;
    CHECK_FALSE(GizmoMath::Apply(start, flat, world, {.m_translation = glm::dvec3(1.0)}, 0.0));
}

TEST_CASE_FIXTURE(EditorUiFixture, "Gizmo: a drag is one step of undo, and Escape puts everything back")
{
    EditedSceneFixture edited;
    SceneEditState state(edited);
    const SceneEntityId cube = SceneOperations(state).Create(EntityTemplate::Cube);
    const Entity entity = edited.scene.ids.Find(cube);
    state.GetSelection().Select(cube);
    state.GetHistory().Clear();
    TransformGizmo gizmo(state);
    gizmo.GetSettings().tool = GizmoTool::Translate;

    EditorCamera camera;
    camera.SetPose(glm::dvec3(0.0, 0.0, 10.0), 0.0, 0.0);
    const ImVec2 size(1280.0f, 720.0f);
    const auto position = [&] {
        return edited.scene.world.GetRegistry().get<TransformComponent>(entity).GetLocal().m_position;
    };
    const auto step = [&](const ImVec2& mouse, bool isDown) {
        ImGui::GetIO().AddMousePosEvent(mouse.x, mouse.y);
        ImGui::GetIO().AddMouseButtonEvent(ImGuiMouseButton_Left, isDown);
        Frame([&] {
            const ViewportProjection projection(camera, ImVec2(0.0f, 0.0f), size);
            gizmo.Update({.projection = projection,
                          .drawList = *ImGui::GetForegroundDrawList(),
                          .canStart = true});
            state.EndFrame();
        });
    };
    const ViewportProjection projection(camera, ImVec2(0.0f, 0.0f), size);
    const ImVec2 origin = *projection.ToScreen(position());
    const ImVec2 grab(origin.x + 60.0f, origin.y);
    const ImVec2 target(origin.x + 160.0f, origin.y);
    const auto drag = [&] {
        step(grab, false);
        step(grab, true);
        step(target, true);
        step(target, true);
    };
    const glm::dvec3 first = position();

    drag();
    REQUIRE(gizmo.IsDragging());
    CHECK(position().x > first.x);
    ImGui::GetIO().AddKeyEvent(ImGuiKey_Escape, true);
    step(target, true);
    ImGui::GetIO().AddKeyEvent(ImGuiKey_Escape, false);
    step(target, false);
    CHECK(position() == first);
    CHECK_FALSE(state.GetHistory().CanUndo());

    drag();
    step(target, false);
    step(target, false);
    CHECK_FALSE(gizmo.IsDragging());
    CHECK(position().x > first.x);
    CHECK(state.Undo());
    CHECK(position() == first);
    CHECK_FALSE(state.GetHistory().CanUndo());
}
