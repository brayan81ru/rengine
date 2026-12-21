#pragma once

#include <RealityCore/Threading/TaskHandle.h>

namespace reality::core
{

struct TaskSlot;

// Result of adding a task to the graph.
struct TaskSubmission
{
    TaskHandle m_handle;
    TaskSlot* m_ready = nullptr; // The task, if the caller must queue it now.
    bool m_hasLessUrgentDependency = false;
};

} // namespace reality::core
