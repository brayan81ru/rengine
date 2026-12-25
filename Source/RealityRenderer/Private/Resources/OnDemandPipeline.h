#pragma once

#include <RealityRenderCore/Shaders/ComputePipelineId.h>
#include <RealityRenderCore/Shaders/ComputePipelineRequest.h>
#include <RealityRenderCore/Shaders/GraphicsPipelineId.h>
#include <RealityRenderCore/Shaders/GraphicsPipelineRequest.h>
#include <RealityRenderCore/Shaders/PipelineLibrary.h>
#include <RealityRenderCore/Shaders/PipelineStatus.h>
#include <RealityRenderCore/Shaders/PipelineUrgency.h>

#include <utility>

namespace reality::renderer
{

// A pipeline that is not requested until somebody is going to use it, because there is something to show without it: the
// debug views, the traced shadows, and the outline and the gizmos in the deployed game.
//
// Ownership: the pass. Threads: the Render Thread.
template <class Request, class Id>
class OnDemandPipeline
{
public:
    // Once, before the rest.
    void SetRequest(Request request) { m_request = std::move(request); }

    // Requests it the first time, without waiting. true if it can be used. One that failed is false forever; the library has
    // logged why.
    bool Prepare(rendercore::PipelineLibrary& pipelines,
                 rendercore::PipelineUrgency urgency = rendercore::PipelineUrgency::InUse)
    {
        if (m_id == Id::Invalid)
        {
            m_id = pipelines.Request(m_request, urgency);
        }
        return pipelines.GetStatus(m_id) == rendercore::PipelineStatus::Ready;
    }

    // nullptr if it is not ready.
    auto* Get(const rendercore::PipelineLibrary& pipelines) const
    {
        return m_id != Id::Invalid ? pipelines.Get(m_id) : nullptr;
    }

private:
    Request m_request{};
    Id m_id = Id::Invalid;
};

using OnDemandGraphicsPipeline =
    OnDemandPipeline<rendercore::GraphicsPipelineRequest, rendercore::GraphicsPipelineId>;
using OnDemandComputePipeline = OnDemandPipeline<rendercore::ComputePipelineRequest, rendercore::ComputePipelineId>;

} // namespace reality::renderer
