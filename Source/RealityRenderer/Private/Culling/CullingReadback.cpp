#include "Culling/CullingReadback.h"

#include "RendererContext.h"
#include "RendererLogCategories.h"

#include <RealityCore/Assert/Assert.h>
#include <RealityCore/Log/Log.h>
#include <RealityRHI/Swapchain/FramesInFlight.h>
#include <RealityRenderCore/RDG/RdgPassContext.h>
#include <RealityRenderCore/RDG/RenderGraph.h>

#include <nvrhi/nvrhi.h>

#include <cstdint>
#include <span>

namespace reality::renderer
{

CullingReadback::CullingReadback(const RendererContext& context)
{
    for (std::uint32_t i = 0; i < rhi::FramesInFlight::kMaxCount + 1; ++i)
    {
        m_readbacks.push_back(std::make_unique<rhi::BufferReadback>(context.device, "Culling counters readback"));
    }
}

rendercore::RdgBufferId CullingReadback::BeginFrame(rendercore::RenderGraph& graph)
{
    if (m_recorded != kNone)
    {
        m_readbacks[m_recorded]->MarkSubmitted(nvrhi::CommandQueue::Graphics);
        m_next = (m_recorded + 1) % m_readbacks.size();
        ++m_pendingCount;
        m_recorded = kNone;
    }
    // From the oldest one, so that the last one read is the newest.
    while (m_pendingCount != 0)
    {
        rhi::BufferReadback& oldest = *m_readbacks[(m_next + m_readbacks.size() - m_pendingCount) % m_readbacks.size()];
        if (!oldest.IsReady())
        {
            break;
        }
        --m_pendingCount;
        CullingCounters counters;
        if (!oldest.Read(std::as_writable_bytes(std::span(&counters, 1))))
        {
            continue; // Already logged.
        }
        m_counters = counters;
        const bool isDropping = counters.droppedItems != 0;
        if (isDropping && !m_isDropReported)
        {
            REALITY_LOG(LogRenderer, Warning,
                        "{} items did not fit in the lists of the culling: there are holes in the image. Raise "
                        "r.Meshlets.MaxNodes, MaxCandidates, MaxVisible or MaxTriangles, or r.Mesh.MaxErrorPixels",
                        counters.droppedItems);
        }
        m_isDropReported = isDropping;
    }

    rendercore::RdgBufferDesc desc;
    desc.byteSize = sizeof(CullingCounters);
    desc.structStride = sizeof(CullingCounters);
    const rendercore::RdgBufferId id = graph.CreateBuffer("Culling.Counters", desc);
    graph.AddPass("CullingCounters.Clear", rendercore::RdgPassKind::Copy)
        .Write(id, rendercore::RdgAccess::CopyWrite, rendercore::RdgLoad::Discard)
        .Execute([id](const rendercore::RdgPassContext& context) {
            const CullingCounters zeros{};
            context.GetCommandList().writeBuffer(&context.GetBuffer(id), &zeros, sizeof(zeros));
        });
    return id;
}

void CullingReadback::AddCopyPass(rendercore::RenderGraph& graph, rendercore::RdgBufferId counters)
{
    REALITY_ASSERT(counters != rendercore::RdgBufferId::Invalid);
    if (m_pendingCount == m_readbacks.size())
    {
        return;
    }
    graph.AddPass("CullingCounters.Copy", rendercore::RdgPassKind::Copy)
        .Read(counters, rendercore::RdgAccess::CopyRead)
        .Flags(rendercore::RdgPassFlags::NeverCull)
        .Execute([this, counters](const rendercore::RdgPassContext& context) {
            if (m_readbacks[m_next]->Record(context.GetCommandList(), context.GetBuffer(counters),
                                            nvrhi::BufferRange(0, sizeof(CullingCounters))))
            {
                m_recorded = m_next;
            }
        });
}

} // namespace reality::renderer
