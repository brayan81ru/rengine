#include <RealityEditor/Selection/SelectionMarks.h>

#include <RealityEditor/Scene/IEditedScene.h>
#include <RealityEditor/Selection/Selection.h>
#include <RealityEditorUI/Theme/EditorTheme.h>
#include <RealityEngine/RenderBridge/SelectedComponent.h>
#include <RealityEngine/Scene/World.h>
#include <RealityEngine/Serialization/SceneContext.h>
#include <RealityEngine/Serialization/SceneEntityIds.h>
#include <RealityEngine/Serialization/SceneIdComponent.h>

#include <unordered_set>
#include <vector>

namespace reality::editor
{

std::optional<ImVec4> SelectionMarks::GetColor(const Selection& selection, engine::SceneEntityId entity) noexcept
{
    if (selection.GetCount() < 2)
    {
        return std::nullopt;
    }
    const editorui::EditorPalette& palette = editorui::EditorTheme::Get().GetPalette();
    if (entity == selection.GetActive())
    {
        return palette.selectionLast;
    }
    return entity == selection.GetEntities().front() ? palette.selectionFirst : palette.selectionOther;
}

void SelectionMarks::Apply(IEditedScene& scene, const Selection& selection)
{
    const engine::SceneContext context = scene.GetContext();
    engine::Registry& registry = context.world.GetRegistry();
    std::size_t marked = 0;
    for (const engine::SceneEntityId id : selection.GetEntities())
    {
        const engine::Entity entity = context.ids.Find(id);
        if (entity == engine::kNullEntity)
        {
            continue;
        }
        const std::optional<ImVec4> color = GetColor(selection, id);
        registry.get_or_emplace<engine::SelectedComponent>(entity).m_color =
            color ? ImGui::ColorConvertFloat4ToU32(*color) : 0u;
        ++marked;
    }
    const auto view = registry.view<engine::SelectedComponent>();
    if (view.size() == marked)
    {
        return; // Nothing else has the mark: every frame without changes ends here, without allocations.
    }
    std::unordered_set<std::uint64_t> selected;
    for (const engine::SceneEntityId id : selection.GetEntities())
    {
        selected.insert(id.m_value);
    }
    std::vector<engine::Entity> unmarked;
    for (const engine::Entity entity : view)
    {
        const engine::SceneIdComponent* const id = registry.try_get<engine::SceneIdComponent>(entity);
        if (id == nullptr || !selected.contains(id->Get().m_value))
        {
            unmarked.push_back(entity);
        }
    }
    registry.remove<engine::SelectedComponent>(unmarked.begin(), unmarked.end());
}

} // namespace reality::editor
