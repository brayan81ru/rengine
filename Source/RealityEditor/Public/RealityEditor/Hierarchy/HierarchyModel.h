#pragma once

#include <RealityEditor/Hierarchy/HierarchyRow.h>
#include <RealityEngine/Serialization/SceneEntityId.h>

#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <unordered_set>
#include <vector>

namespace reality::editor
{

class IEditedScene;

// The tree of the scene as a flat list of the rows that are not folded, so that only those on the screen are drawn. Without
// Dear ImGui: for tests too.
//
// Ownership: HierarchyPanel. Threads: the Game Thread.
class HierarchyModel
{
public:
    // Once per frame. Without recursion. The entities without SceneEntityId receive one.
    void Update(IEditedScene& scene);

    // In the order of engine::SiblingOrder, each entity followed by its children if it is open.
    std::span<const HierarchyRow> GetRows() const noexcept { return m_rows; }

    // Shows only the entities whose name has the text, ignoring the case, and their ancestors, all of them open. Without
    // it, what was open stays so.
    void SetFilter(std::string_view filter) { m_filter = filter; }

    void SetOpen(engine::SceneEntityId entity, bool isOpen);

    // Opens its ancestors. For what is selected in the viewport.
    void Reveal(IEditedScene& scene, engine::SceneEntityId entity);

    // The rows between both, included, in their order: a selection with Shift. Empty if one is not visible.
    std::vector<engine::SceneEntityId> GetRange(engine::SceneEntityId first, engine::SceneEntityId last) const;

    // The position of a row, or GetRows().size().
    std::size_t Find(engine::SceneEntityId entity) const noexcept;

private:
    std::vector<HierarchyRow> m_rows;
    std::unordered_set<std::uint64_t> m_open; // Forgotten with the scene.
    std::string m_filter;
    std::uint64_t m_generation = 0;
};

} // namespace reality::editor
