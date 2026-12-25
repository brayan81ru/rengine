#include <RealityEditor/Selection/Selection.h>

#include <RealityCore/Assert/Assert.h>
#include <RealityEditor/Scene/IEditedScene.h>
#include <RealityEngine/Serialization/SceneContext.h>
#include <RealityEngine/Serialization/SceneEntityIds.h>

#include <algorithm>
#include <unordered_set>
#include <utility>

namespace reality::editor
{

bool Selection::Contains(engine::SceneEntityId entity) const noexcept
{
    return std::ranges::find(m_state.m_entities, entity) != m_state.m_entities.end();
}

void Selection::Select(engine::SceneEntityId entity)
{
    REALITY_ASSERT(entity.m_value != 0);
    if (entity.m_value != 0)
    {
        SetState({{entity}, entity});
    }
}

void Selection::Toggle(engine::SceneEntityId entity)
{
    REALITY_ASSERT(entity.m_value != 0);
    if (entity.m_value == 0)
    {
        return;
    }
    SelectionState state = m_state;
    if (std::erase(state.m_entities, entity) == 0)
    {
        state.m_entities.push_back(entity);
        state.m_active = entity;
    }
    else
    {
        state.m_active = state.m_entities.empty() ? engine::SceneEntityId{} : state.m_entities.back();
    }
    SetState(state);
}

void Selection::Set(std::span<const engine::SceneEntityId> entities, bool isAdditive)
{
    SelectionState state = isAdditive ? m_state : SelectionState{};
    std::unordered_set<std::uint64_t> present;
    for (const engine::SceneEntityId entity : state.m_entities)
    {
        present.insert(entity.m_value);
    }
    for (const engine::SceneEntityId entity : entities)
    {
        if (entity.m_value == 0)
        {
            continue;
        }
        if (present.insert(entity.m_value).second)
        {
            state.m_entities.push_back(entity);
        }
        state.m_active = entity;
    }
    SetState(state);
}

void Selection::SetState(const SelectionState& state)
{
    if (state != m_state)
    {
        m_state = state;
        ++m_revision;
    }
}

void Selection::Clear()
{
    SetState({});
}

void Selection::Prune(IEditedScene& scene)
{
    const engine::SceneContext context = scene.GetContext();
    const std::size_t removed = std::erase_if(m_state.m_entities, [&context](engine::SceneEntityId entity) {
        return context.ids.Find(entity) == engine::kNullEntity;
    });
    if (removed == 0)
    {
        return;
    }
    if (!Contains(m_state.m_active))
    {
        m_state.m_active = m_state.m_entities.empty() ? engine::SceneEntityId{} : m_state.m_entities.back();
    }
    ++m_revision;
}

} // namespace reality::editor
