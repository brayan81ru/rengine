#include <RealityRHI/Device/PipelineCreationMonitor.h>

#include "Device/PipelineCreationHooks.h"

namespace reality::rhi
{

PipelineCreationStats PipelineCreationMonitor::GetStats() noexcept
{
    return PipelineCreationHooks::GetStats();
}

} // namespace reality::rhi
