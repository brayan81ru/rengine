#pragma once

namespace reality::core
{

struct TaskSlot;

// One pending dependency: m_dependent waits for m_source. It is in one list of each of the two, and
// leaves both when the source completes.
struct TaskEdge
{
    TaskSlot* m_dependent = nullptr;
    TaskSlot* m_source = nullptr;
    TaskEdge* m_next = nullptr; // Dependents of the source. Also links the free list.
    TaskEdge* m_previousDependency = nullptr; // Dependencies of the dependent.
    TaskEdge* m_nextDependency = nullptr;
};

} // namespace reality::core
