#pragma once

#include <RealityEngine/Serialization/SceneEntityId.h>

#include <vector>

namespace reality::editor
{

// What is selected, as a value: the undo keeps it with each step. See Selection.
struct SelectionState
{
    std::vector<engine::SceneEntityId> m_entities{}; // In the order in which they were selected, without repetitions.
    engine::SceneEntityId m_active{}; // One of m_entities. Zero if and only if it is empty.

    friend bool operator==(const SelectionState&, const SelectionState&) = default;
};

} // namespace reality::editor
