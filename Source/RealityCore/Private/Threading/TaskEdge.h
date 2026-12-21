#pragma once

namespace reality::core
{

struct TaskSlot;

// One pending dependency: m_dependent waits for the slot whose list holds this edge.
struct TaskEdge
{
    TaskSlot* m_dependent = nullptr;
    TaskEdge* m_next = nullptr; // Also links the free list.
};

} // namespace reality::core
