#include <RealityRenderCore/RDG/RdgPassContext.h>

#include <RealityCore/Assert/Assert.h>
#include <RealityRenderCore/RDG/RenderGraph.h>
#include <RealityRenderCore/Transient/TransientResource.h>

#include <algorithm>
#include <cstdint>

namespace reality::rendercore
{

namespace
{

// Only used by asserts, which Shipping compiles out.
[[maybe_unused]] bool IsDeclared(const RenderGraph& graph, RdgPassId pass, std::uint32_t resource)
{
    const auto accesses = graph.GetAccesses(graph.GetPasses()[ToIndex(pass)]);
    return std::any_of(accesses.begin(), accesses.end(),
                       [resource](const RdgResourceAccess& access) { return access.resource == resource; });
}

} // namespace

RdgPassContext::RdgPassContext(nvrhi::ICommandList& commandList, const RenderGraph& graph, RdgPassId pass,
                               std::span<const TransientResource> transients,
                               nvrhi::IFramebuffer* framebuffer) noexcept
    : m_commandList(commandList)
    , m_graph(graph)
    , m_transients(transients)
    , m_framebuffer(framebuffer)
    , m_pass(pass)
{
}

nvrhi::ITexture& RdgPassContext::GetTexture(RdgTextureId texture) const
{
    const std::uint32_t index = ToIndex(texture);
    REALITY_ASSERT(IsDeclared(m_graph, m_pass, index));
    const RdgResource& resource = m_graph.GetResources()[index];
    nvrhi::ITexture* const physical =
        resource.IsImported() ? resource.externalTexture : m_transients[index].texture.Get();
    REALITY_ASSERT(physical != nullptr);
    return *physical;
}

nvrhi::IBuffer& RdgPassContext::GetBuffer(RdgBufferId buffer) const
{
    const std::uint32_t index = ToIndex(buffer);
    REALITY_ASSERT(IsDeclared(m_graph, m_pass, index));
    const RdgResource& resource = m_graph.GetResources()[index];
    nvrhi::IBuffer* const physical =
        resource.IsImported() ? resource.externalBuffer : m_transients[index].buffer.Get();
    REALITY_ASSERT(physical != nullptr);
    return *physical;
}

nvrhi::rt::IAccelStruct& RdgPassContext::GetAccelStruct(RdgAccelStructId accelStruct) const
{
    const std::uint32_t index = ToIndex(accelStruct);
    REALITY_ASSERT(IsDeclared(m_graph, m_pass, index));
    nvrhi::rt::IAccelStruct* const physical = m_graph.GetResources()[index].externalAccelStruct;
    REALITY_ASSERT(physical != nullptr);
    return *physical;
}

nvrhi::IFramebuffer& RdgPassContext::GetFramebuffer() const
{
    REALITY_ASSERT(m_framebuffer != nullptr);
    return *m_framebuffer;
}

} // namespace reality::rendercore
