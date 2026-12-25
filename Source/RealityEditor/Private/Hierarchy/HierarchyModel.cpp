#include <RealityEditor/Hierarchy/HierarchyModel.h>

#include <RealityEditor/Scene/EntityAppearance.h>
#include <RealityEditor/Scene/IEditedScene.h>
#include <RealityEditorUI/Widgets/SearchField.h>
#include <RealityEngine/Scene/World.h>
#include <RealityEngine/Serialization/SceneContext.h>
#include <RealityEngine/Serialization/SceneEntityIds.h>
#include <RealityEngine/Transform/HierarchyComponent.h>
#include <RealityEngine/Transform/SiblingOrder.h>

#include <algorithm>

namespace reality::editor
{

void HierarchyModel::Update(IEditedScene& scene)
{
    if (scene.GetGeneration() != m_generation)
    {
        m_generation = scene.GetGeneration();
        m_open.clear();
    }
    const engine::SceneContext context = scene.GetContext();
    const engine::Registry& registry = context.world.GetRegistry();
    for (const engine::Entity entity : context.world.GetRegistry().view<engine::Entity>())
    {
        context.ids.GetOrCreate(entity);
    }

    struct Node
    {
        engine::Entity entity;
        std::size_t parent; // In rows.
        std::uint32_t depth;
    };
    constexpr std::size_t kNone = static_cast<std::size_t>(-1);
    const bool isFiltered = !m_filter.empty();

    m_rows.clear();
    std::vector<std::size_t> parents; // Of each row, to filter.
    std::vector<Node> stack;
    const std::vector<engine::Entity> roots = engine::SiblingOrder::GetRoots(context.world, context.ids);
    for (auto root = roots.rbegin(); root != roots.rend(); ++root)
    {
        stack.push_back({*root, kNone, 0});
    }
    std::vector<engine::Entity> children;
    while (!stack.empty())
    {
        const Node node = stack.back();
        stack.pop_back();
        children.clear();
        if (const auto* const links = registry.try_get<engine::HierarchyComponent>(node.entity))
        {
            for (engine::Entity child = links->GetFirstChild(); child != engine::kNullEntity;
                 child = registry.get<engine::HierarchyComponent>(child).GetNextSibling())
            {
                children.push_back(child);
            }
        }
        HierarchyRow row;
        row.m_id = context.ids.Get(node.entity);
        row.m_entity = node.entity;
        row.m_parent = node.parent == kNone ? engine::SceneEntityId{} : m_rows[node.parent].m_id;
        row.m_depth = node.depth;
        row.m_hasChildren = !children.empty();
        row.m_isOpen = row.m_hasChildren && (isFiltered || m_open.contains(row.m_id.m_value));
        const std::size_t index = m_rows.size();
        m_rows.push_back(row);
        parents.push_back(node.parent);
        if (row.m_isOpen)
        {
            for (auto child = children.rbegin(); child != children.rend(); ++child)
            {
                stack.push_back({*child, index, node.depth + 1});
            }
        }
    }
    if (!isFiltered)
    {
        return;
    }

    // From the last one: the children come after their parent.
    std::vector<char> isShown(m_rows.size(), 0);
    std::vector<char> hasShownChild(m_rows.size(), 0);
    for (std::size_t i = m_rows.size(); i-- > 0;)
    {
        isShown[i] = isShown[i] != 0
            || editorui::MatchesSearch(EntityAppearance::GetName(context.world, m_rows[i].m_entity), m_filter);
        if (isShown[i] != 0 && parents[i] != kNone)
        {
            isShown[parents[i]] = 1;
            hasShownChild[parents[i]] = 1;
        }
    }
    std::size_t count = 0;
    for (std::size_t i = 0; i < m_rows.size(); ++i)
    {
        if (isShown[i] != 0)
        {
            HierarchyRow row = m_rows[i];
            row.m_hasChildren = hasShownChild[i] != 0;
            row.m_isOpen = row.m_hasChildren;
            m_rows[count++] = row;
        }
    }
    m_rows.resize(count);
}

void HierarchyModel::SetOpen(engine::SceneEntityId entity, bool isOpen)
{
    if (isOpen)
    {
        m_open.insert(entity.m_value);
    }
    else
    {
        m_open.erase(entity.m_value);
    }
}

void HierarchyModel::Reveal(IEditedScene& scene, engine::SceneEntityId entity)
{
    const engine::SceneContext context = scene.GetContext();
    const engine::Registry& registry = context.world.GetRegistry();
    engine::Entity current = context.ids.Find(entity);
    while (current != engine::kNullEntity)
    {
        const auto* const links = registry.try_get<engine::HierarchyComponent>(current);
        current = links != nullptr ? links->GetParent() : engine::kNullEntity;
        if (current != engine::kNullEntity)
        {
            m_open.insert(context.ids.GetOrCreate(current).m_value);
        }
    }
}

std::vector<engine::SceneEntityId> HierarchyModel::GetRange(engine::SceneEntityId first,
                                                            engine::SceneEntityId last) const
{
    std::size_t begin = Find(first);
    std::size_t end = Find(last);
    if (begin == m_rows.size() || end == m_rows.size())
    {
        return {};
    }
    if (begin > end)
    {
        std::swap(begin, end);
    }
    std::vector<engine::SceneEntityId> range;
    range.reserve(end - begin + 1);
    for (std::size_t i = begin; i <= end; ++i)
    {
        range.push_back(m_rows[i].m_id);
    }
    return range;
}

std::size_t HierarchyModel::Find(engine::SceneEntityId entity) const noexcept
{
    const auto found = std::ranges::find(m_rows, entity, &HierarchyRow::m_id);
    return static_cast<std::size_t>(found - m_rows.begin());
}

} // namespace reality::editor
