#include <RealityEditor/Gizmos/TransformGizmo.h>

#include <RealityCore/CVar/CVar.h>
#include <RealityEditor/Commands/SceneEditState.h>
#include <RealityEditor/Gizmos/GizmoDrawing.h>
#include <RealityEditor/Gizmos/GizmoGeometry.h>
#include <RealityEditor/Gizmos/GizmoMath.h>
#include <RealityEditor/Scene/IEditedScene.h>
#include <RealityEditor/Viewport/ViewportToolFrame.h>
#include <RealityEditorUI/Theme/EditorTheme.h>
#include <RealityEngine/Scene/World.h>
#include <RealityEngine/Serialization/SceneContext.h>
#include <RealityEngine/Serialization/SceneEntityIds.h>
#include <RealityEngine/Transform/HierarchyComponent.h>
#include <RealityEngine/Transform/TransformComponent.h>

#include <algorithm>
#include <utility>

namespace reality::editor
{
namespace
{

core::CVar<bool> CVarShowGizmos("sys.Editor.Viewport.ShowGizmos", true, "The gizmo of the selection over the scene.");

engine::Entity GetParent(const engine::Registry& registry, engine::Entity entity)
{
    const auto* const hierarchy = registry.try_get<engine::HierarchyComponent>(entity);
    return hierarchy != nullptr ? hierarchy->GetParent() : engine::kNullEntity;
}

PropertyAddress LocalAddress()
{
    return {std::string(TransformPropertySource::kComponent), "Local"};
}

const char* GetLabel(GizmoTool tool)
{
    return tool == GizmoTool::Translate ? "Move" : tool == GizmoTool::Rotate ? "Rotate" : "Scale";
}

} // namespace

std::vector<TransformGizmo::Target> TransformGizmo::CollectTargets() const
{
    std::vector<Target> targets;
    const Selection& selection = m_state.GetSelection();
    if (selection.IsEmpty())
    {
        return targets;
    }
    const engine::SceneContext context = m_state.GetScene().GetContext();
    const engine::Registry& registry = context.world.GetRegistry();
    targets.reserve(selection.GetCount());
    for (const engine::SceneEntityId id : selection.GetEntities())
    {
        const engine::Entity entity = context.ids.Find(id);
        if (entity == engine::kNullEntity || !registry.all_of<engine::TransformComponent>(entity))
        {
            continue;
        }
        bool hasSelectedAncestor = false;
        for (engine::Entity parent = GetParent(registry, entity);
             parent != engine::kNullEntity && !hasSelectedAncestor; parent = GetParent(registry, parent))
        {
            hasSelectedAncestor = selection.Contains(context.ids.GetOrCreate(parent));
        }
        if (hasSelectedAncestor)
        {
            continue;
        }
        const engine::Entity parent = GetParent(registry, entity);
        Target target;
        target.entity = id;
        target.startLocal = registry.get<engine::TransformComponent>(entity).GetLocal();
        if (parent != engine::kNullEntity)
        {
            target.parentWorld = context.world.GetTransforms().GetWorld(parent);
        }
        target.pivot = context.world.GetTransforms().GetWorld(entity).m_position;
        targets.push_back(target);
    }
    if (m_settings.pivot == GizmoPivot::Center && !targets.empty())
    {
        glm::dvec3 center(0.0);
        for (const Target& target : targets)
        {
            center += target.pivot;
        }
        center /= static_cast<double>(targets.size());
        for (Target& target : targets)
        {
            target.pivot = center;
        }
    }
    return targets;
}

std::optional<GizmoFrame> TransformGizmo::MakeFrame(const std::vector<Target>& targets) const
{
    if (targets.empty())
    {
        return std::nullopt;
    }
    const engine::SceneContext context = m_state.GetScene().GetContext();
    const engine::Registry& registry = context.world.GetRegistry();
    const auto isTarget = [&targets](engine::SceneEntityId id) {
        return std::ranges::any_of(targets, [id](const Target& target) { return target.entity == id; });
    };
    // The active one, or the selected ancestor that moves it.
    engine::SceneEntityId reference = targets.front().entity;
    for (engine::Entity entity = context.ids.Find(m_state.GetSelection().GetActive()); entity != engine::kNullEntity;
         entity = GetParent(registry, entity))
    {
        if (const engine::SceneEntityId id = context.ids.GetOrCreate(entity); isTarget(id))
        {
            reference = id;
            break;
        }
    }

    GizmoFrame frame;
    glm::dvec3 center(0.0);
    for (const Target& target : targets)
    {
        const engine::Entity entity = context.ids.Find(target.entity);
        if (entity == engine::kNullEntity)
        {
            return std::nullopt;
        }
        const core::WorldTransform world = context.world.GetTransforms().GetWorld(entity);
        center += world.m_position;
        if (target.entity != reference)
        {
            continue;
        }
        frame.m_origin = world.m_position;
        // Scale always along the axes of the entity.
        if (m_settings.space == GizmoSpace::Local || m_settings.tool == GizmoTool::Scale)
        {
            for (glm::dvec3& axis : frame.m_axes)
            {
                axis = glm::normalize(world.m_rotation * axis);
            }
        }
    }
    if (m_settings.pivot == GizmoPivot::Center)
    {
        frame.m_origin = center / static_cast<double>(targets.size());
    }
    return frame;
}

void TransformGizmo::Start(const ViewportToolFrame& frame, const GizmoFrame& gizmo, GizmoHandle handle)
{
    std::vector<PropertyObject> objects;
    objects.reserve(m_targets.size());
    for (const Target& target : m_targets)
    {
        objects.push_back(PropertyObject::Of(target.entity));
    }
    m_state.GetSession().Begin(
        PropertyHandle(m_state.GetSource(TransformPropertySource::kComponent), std::move(objects), LocalAddress()),
        GetLabel(m_settings.tool));
    m_drag.emplace(frame.projection, gizmo, handle, m_settings.tool, ImGui::GetIO().MousePos);
}

void TransformGizmo::Apply()
{
    IPropertySource& source = m_state.GetSource(TransformPropertySource::kComponent);
    const PropertyAddress address = LocalAddress();
    for (const Target& target : m_targets)
    {
        const std::optional<core::WorldTransform> local = GizmoMath::Apply(
            target.startLocal, target.parentWorld, target.pivot, m_drag->GetDelta(), m_settings.scaleSnap);
        const PropertyObject object = PropertyObject::Of(target.entity);
        const PropertyValue value = local ? source.Read(object, address) : PropertyValue{};
        if (core::WorldTransform* const live = value.Get<core::WorldTransform>())
        {
            *live = *local;
            static_cast<void>(m_state.GetSession().Set(object, value));
        }
    }
}

bool TransformGizmo::Update(const ViewportToolFrame& frame)
{
    PropertyEditSession& session = m_state.GetSession();
    const bool isShown = CVarShowGizmos.Get();
    const float scale = editorui::EditorTheme::Get().GetScale();
    if (m_drag)
    {
        // Another edit, or another scene, took its place.
        if (!session.IsEditing())
        {
            m_drag.reset();
            return false;
        }
        const ImGuiIO& io = ImGui::GetIO();
        if (frame.isInterrupted || !isShown || ImGui::IsKeyPressed(ImGuiKey_Escape, false))
        {
            session.Cancel();
            m_drag.reset();
            return true;
        }
        m_settings.ReadSnap(io.KeyCtrl);
        static_cast<void>(m_drag->Update(frame.projection, m_settings, io.MousePos));
        session.KeepAlive();
        Apply();
        if (!ImGui::IsMouseDown(ImGuiMouseButton_Left))
        {
            session.Finish();
            m_drag.reset();
            return true;
        }
        if (const std::optional<GizmoFrame> current = MakeFrame(m_targets))
        {
            const GizmoGeometry geometry(frame.projection, *current, m_drag->GetTool(), scale);
            GizmoDrawing::Draw(frame.drawList, geometry, m_drag->GetHandle());
        }
        GizmoDrawing::DrawFeedback(frame.drawList, frame.projection, *m_drag);
        return true;
    }

    if (!isShown || m_settings.tool == GizmoTool::Select)
    {
        return false;
    }
    m_targets = CollectTargets();
    const std::optional<GizmoFrame> gizmo = MakeFrame(m_targets);
    if (!gizmo)
    {
        return false;
    }
    const GizmoGeometry geometry(frame.projection, *gizmo, m_settings.tool, scale);
    const GizmoHandle hovered = frame.canStart ? geometry.HitTest(ImGui::GetIO().MousePos) : GizmoHandle{};
    GizmoDrawing::Draw(frame.drawList, geometry, hovered);
    if (hovered && ImGui::IsMouseClicked(ImGuiMouseButton_Left))
    {
        Start(frame, *gizmo, hovered);
    }
    return static_cast<bool>(hovered);
}

} // namespace reality::editor
