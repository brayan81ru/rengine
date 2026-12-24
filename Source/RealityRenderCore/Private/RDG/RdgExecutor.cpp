#include <RealityRenderCore/RDG/RdgExecutor.h>

#include "../RenderCoreLogCategories.h"
#include "../Transient/TransientCVars.h"
#include "RdgSubresources.h"

#include <RealityCore/Log/Log.h>
#include <RealityRHI/Device/Device.h>
#include <RealityRHI/Resources/FullBarrier.h>
#include <RealityRenderCore/RDG/RdgAccessRules.h>
#include <RealityRenderCore/RDG/RdgCompiledGraph.h>
#include <RealityRenderCore/RDG/RdgGpuTimer.h>
#include <RealityRenderCore/RDG/RdgPassContext.h>
#include <RealityRenderCore/RDG/RenderGraph.h>
#include <RealityRenderCore/Transient/TransientRequest.h>
#include <RealityRenderCore/Transient/TransientResource.h>
#include <RealityRenderCore/Transient/TransientResourcePool.h>

#include <algorithm>
#include <array>
#include <cstdint>
#include <exception>
#include <numeric>
#include <span>
#include <vector>

namespace reality::rendercore
{

namespace
{

using nvrhi::ResourceStates;

struct FramebufferTarget
{
    nvrhi::ITexture* texture = nullptr;
    nvrhi::TextureSubresourceSet subresources;
    nvrhi::Format format = nvrhi::Format::UNKNOWN;

    bool operator==(const FramebufferTarget&) const = default;
};

struct FramebufferKey
{
    std::array<FramebufferTarget, nvrhi::c_MaxRenderTargets> colors;
    FramebufferTarget depth;
    bool isDepthReadOnly = false;

    bool operator==(const FramebufferKey&) const = default;
};

// The framebuffer holds its textures, so their pointers cannot be reused while it is kept.
struct CachedFramebuffer
{
    FramebufferKey key;
    nvrhi::FramebufferHandle framebuffer;
    std::uint64_t lastUsed = 0;
};

// Leaves the automatic barriers of NVRHI on, and no state cached by it, however Execute ends.
class BarrierRestorer
{
public:
    explicit BarrierRestorer(nvrhi::ICommandList& commandList) noexcept
        : m_commandList(commandList)
    {
    }

    ~BarrierRestorer()
    {
        m_commandList.setEnableAutomaticBarriers(true);
        m_commandList.clearState();
    }

    BarrierRestorer(const BarrierRestorer&) = delete;
    BarrierRestorer& operator=(const BarrierRestorer&) = delete;

private:
    nvrhi::ICommandList& m_commandList;
};

// NVRHI places the barrier between two UAV uses of only the first subresource of a range, so ranges that go
// to UnorderedAccess are given to it one subresource at a time.
void SetTextureState(nvrhi::ICommandList& commandList, nvrhi::ITexture& texture, const RdgResource& resource,
                     const nvrhi::TextureSubresourceSet& subresources, ResourceStates after)
{
    if ((after & ResourceStates::UnorderedAccess) == ResourceStates::Unknown)
    {
        commandList.setTextureState(&texture, subresources, after);
        return;
    }
    const nvrhi::TextureSubresourceSet range = ResolveSubresources(subresources, resource.texture);
    ForEachSubresource(resource, range, [&](std::uint32_t, std::uint32_t mip, std::uint32_t slice) {
        commandList.setTextureState(&texture, nvrhi::TextureSubresourceSet(mip, 1, slice, 1), after);
    });
}

} // namespace

struct RdgExecutor::Impl
{
    Impl(rhi::Device& usedDevice, TransientResourcePool& usedPool, RdgGpuTimer* usedTimer)
        : device(usedDevice)
        , pool(usedPool)
        , timer(usedTimer)
    {
    }

    rhi::Device& device;
    TransientResourcePool& pool;
    RdgGpuTimer* timer; // Optional.
    std::uint64_t graphCount = 0;
    std::vector<CachedFramebuffer> framebuffers;
    // Working memory of the graph in execution.
    std::vector<TransientRequest> requests;
    std::vector<TransientResource> results;
    std::vector<TransientResource> transients; // Indexed as the resources.
    std::vector<nvrhi::IFramebuffer*> passFramebuffers; // Indexed as RdgCompiledGraph::passes.
    // The resources by the group that uses them first: those of group i are [firstOfGroup[i], firstOfGroup[i + 1]).
    std::vector<std::uint32_t> resourcesByGroup;
    std::vector<std::uint32_t> firstOfGroup;
    std::vector<std::uint32_t> nextOfGroup; // Of SortResources.

    bool Prepare(const RenderGraph& graph, const RdgCompiledGraph& compiled);
    void SortResources(const RdgCompiledGraph& compiled);
    std::span<const std::uint32_t> GetFirstUsed(std::uint32_t group) const;
    nvrhi::IFramebuffer* GetFramebuffer(const RenderGraph& graph, const RdgPass& pass);
    nvrhi::ITexture* GetTexture(const RenderGraph& graph, std::uint32_t resource) const;
    nvrhi::IBuffer* GetBuffer(const RenderGraph& graph, std::uint32_t resource) const;
    void RecordGroup(const RenderGraph& graph, const RdgCompiledGraph& compiled, std::uint32_t group,
                     nvrhi::ICommandList& commandList);
    void RecordClears(const RenderGraph& graph, const RdgPass& pass, nvrhi::ICommandList& commandList) const;
    void RecordFinalStates(const RenderGraph& graph, const RdgCompiledGraph& compiled,
                           nvrhi::ICommandList& commandList) const;
};

nvrhi::ITexture* RdgExecutor::Impl::GetTexture(const RenderGraph& graph, std::uint32_t resource) const
{
    const RdgResource& declared = graph.GetResources()[resource];
    return declared.IsImported() ? declared.externalTexture : transients[resource].texture.Get();
}

nvrhi::IBuffer* RdgExecutor::Impl::GetBuffer(const RenderGraph& graph, std::uint32_t resource) const
{
    const RdgResource& declared = graph.GetResources()[resource];
    return declared.IsImported() ? declared.externalBuffer : transients[resource].buffer.Get();
}

void RdgExecutor::Impl::SortResources(const RdgCompiledGraph& compiled)
{
    // A counting sort, which keeps their order inside of each group.
    firstOfGroup.assign(compiled.groups.size() + 1, 0);
    for (const RdgLifetime& lifetime : compiled.lifetimes)
    {
        if (lifetime.IsUsed())
        {
            ++firstOfGroup[lifetime.firstGroup + 1];
        }
    }
    std::partial_sum(firstOfGroup.begin(), firstOfGroup.end(), firstOfGroup.begin());
    resourcesByGroup.resize(firstOfGroup.back());
    nextOfGroup.assign(firstOfGroup.begin(), firstOfGroup.end() - 1);
    for (std::uint32_t i = 0; i < compiled.lifetimes.size(); ++i)
    {
        if (compiled.lifetimes[i].IsUsed())
        {
            resourcesByGroup[nextOfGroup[compiled.lifetimes[i].firstGroup]++] = i;
        }
    }
}

std::span<const std::uint32_t> RdgExecutor::Impl::GetFirstUsed(std::uint32_t group) const
{
    return std::span(resourcesByGroup).subspan(firstOfGroup[group], firstOfGroup[group + 1] - firstOfGroup[group]);
}

// Everything that can fail, before recording anything.
bool RdgExecutor::Impl::Prepare(const RenderGraph& graph, const RdgCompiledGraph& compiled)
{
    const std::span<const RdgResource> resources = graph.GetResources();
    requests.clear();
    for (std::size_t i = 0; i < resources.size(); ++i)
    {
        if (!resources[i].IsImported() && compiled.lifetimes[i].IsUsed())
        {
            requests.push_back({&resources[i], compiled.lifetimes[i]});
        }
    }
    results.assign(requests.size(), TransientResource{});
    if (!pool.Acquire(requests, results))
    {
        return false;
    }
    transients.assign(resources.size(), TransientResource{});
    for (std::size_t i = 0; i < requests.size(); ++i)
    {
        transients[static_cast<std::size_t>(requests[i].resource - resources.data())] = std::move(results[i]);
    }

    passFramebuffers.assign(compiled.passes.size(), nullptr);
    for (const RdgPassGroup& group : compiled.groups)
    {
        const RdgPass& pass = graph.GetPasses()[ToIndex(compiled.passes[group.firstPass])];
        if (pass.kind != RdgPassKind::Raster || (pass.colorCount == 0 && pass.depth.texture == RdgTextureId::Invalid))
        {
            continue;
        }
        nvrhi::IFramebuffer* const framebuffer = GetFramebuffer(graph, pass);
        if (framebuffer == nullptr)
        {
            REALITY_LOG(LogRenderCore, Error, "RDG: no framebuffer for pass '{}'", pass.name);
            return false;
        }
        // Merged passes have the same attachments, and NVRHI ends the render pass if the framebuffer changes.
        std::fill_n(passFramebuffers.begin() + group.firstPass, group.passCount, framebuffer);
    }
    return true;
}

nvrhi::IFramebuffer* RdgExecutor::Impl::GetFramebuffer(const RenderGraph& graph, const RdgPass& pass)
{
    FramebufferKey key;
    std::size_t count = 0;
    for (const RdgColorAttachment& color : graph.GetColorAttachments(pass))
    {
        key.colors[count++] = {
            GetTexture(graph, ToIndex(color.texture)),
            nvrhi::TextureSubresourceSet(color.mipLevel, 1, color.firstSlice, color.sliceCount), color.format};
    }
    const RdgDepthAttachment& depth = pass.depth;
    if (depth.texture != RdgTextureId::Invalid)
    {
        key.depth = {GetTexture(graph, ToIndex(depth.texture)),
                     nvrhi::TextureSubresourceSet(depth.mipLevel, 1, depth.firstSlice, depth.sliceCount),
                     nvrhi::Format::UNKNOWN};
        key.isDepthReadOnly = depth.isReadOnly;
    }

    for (CachedFramebuffer& cached : framebuffers)
    {
        if (cached.key == key)
        {
            cached.lastUsed = graphCount;
            return cached.framebuffer.Get();
        }
    }

    nvrhi::FramebufferDesc desc;
    for (std::size_t i = 0; i < count; ++i)
    {
        desc.addColorAttachment(nvrhi::FramebufferAttachment()
                                    .setTexture(key.colors[i].texture)
                                    .setSubresources(key.colors[i].subresources)
                                    .setFormat(key.colors[i].format));
    }
    if (key.depth.texture != nullptr)
    {
        desc.setDepthAttachment(nvrhi::FramebufferAttachment()
                                    .setTexture(key.depth.texture)
                                    .setSubresources(key.depth.subresources)
                                    .setReadOnly(key.isDepthReadOnly));
    }
    try
    {
        nvrhi::FramebufferHandle framebuffer = device.GetNvrhi().createFramebuffer(desc);
        if (!framebuffer)
        {
            return nullptr;
        }
        framebuffers.push_back({key, std::move(framebuffer), graphCount});
        return framebuffers.back().framebuffer.Get();
    }
    catch (const std::exception& error)
    {
        REALITY_LOG(LogRenderCore, Error, "RDG: creating a framebuffer failed: {}", error.what());
        return nullptr;
    }
}

void RdgExecutor::Impl::RecordClears(const RenderGraph& graph, const RdgPass& pass,
                                     nvrhi::ICommandList& commandList) const
{
    for (const RdgColorAttachment& color : graph.GetColorAttachments(pass))
    {
        if (color.load != RdgLoad::Clear)
        {
            continue;
        }
        nvrhi::ITexture* const texture = GetTexture(graph, ToIndex(color.texture));
        const nvrhi::TextureSubresourceSet subresources(color.mipLevel, 1, color.firstSlice, color.sliceCount);
        const nvrhi::Format format = graph.GetResources()[ToIndex(color.texture)].texture.format;
        if (nvrhi::getFormatInfo(format).kind == nvrhi::FormatKind::Integer)
        {
            commandList.clearTextureUInt(texture, subresources, static_cast<std::uint32_t>(color.clearColor.r));
        }
        else
        {
            commandList.clearTextureFloat(texture, subresources, color.clearColor);
        }
    }

    const RdgDepthAttachment& depth = pass.depth;
    if (depth.texture != RdgTextureId::Invalid && depth.load == RdgLoad::Clear)
    {
        const nvrhi::Format format = graph.GetResources()[ToIndex(depth.texture)].texture.format;
        commandList.clearDepthStencilTexture(
            GetTexture(graph, ToIndex(depth.texture)),
            nvrhi::TextureSubresourceSet(depth.mipLevel, 1, depth.firstSlice, depth.sliceCount), true,
            depth.clearDepth, nvrhi::getFormatInfo(format).hasStencil, depth.clearStencil);
    }
}

void RdgExecutor::Impl::RecordGroup(const RenderGraph& graph, const RdgCompiledGraph& compiled,
                                    std::uint32_t group, nvrhi::ICommandList& commandList)
{
    const RdgPassGroup& passGroup = compiled.groups[group];
    const std::span<const RdgResource> resources = graph.GetResources();
    if (timer != nullptr)
    {
        const RdgPass& first = graph.GetPasses()[ToIndex(compiled.passes[passGroup.firstPass])];
        timer->BeginGroup(commandList, first.name, passGroup.passCount);
    }

    bool needsFullBarrier = passGroup.needsFullBarrier;
    const std::span<const std::uint32_t> firstUsed = GetFirstUsed(group);
    for (const std::uint32_t i : firstUsed)
    {
        needsFullBarrier = needsFullBarrier || transients[i].isReusingMemory;
    }
    if (needsFullBarrier)
    {
        rhi::FullBarrier::Record(commandList);
    }

    for (const std::uint32_t i : firstUsed)
    {
        const ResourceStates state =
            resources[i].IsImported() ? resources[i].externalStates.before : RdgAccessRules::kDiscardedState;
        if (state == ResourceStates::Unknown)
        {
            continue; // NVRHI tracks it.
        }
        if (resources[i].type == RdgResourceType::Texture)
        {
            commandList.beginTrackingTextureState(GetTexture(graph, i), nvrhi::AllSubresources, state);
        }
        else
        {
            commandList.beginTrackingBufferState(GetBuffer(graph, i), state);
        }
    }

    commandList.setEnableAutomaticBarriers(true);
    for (const RdgPassId id : compiled.GetPasses(passGroup))
    {
        RecordClears(graph, graph.GetPasses()[ToIndex(id)], commandList);
    }

    for (const RdgTransition& transition : compiled.GetTransitions(passGroup))
    {
        const RdgResource& resource = resources[transition.resource];
        if (resource.type == RdgResourceType::Texture)
        {
            SetTextureState(commandList, *GetTexture(graph, transition.resource), resource, transition.subresources,
                            transition.after);
        }
        else if (resource.type == RdgResourceType::AccelStruct)
        {
            commandList.setAccelStructState(resource.externalAccelStruct, transition.after);
        }
        else
        {
            commandList.setBufferState(GetBuffer(graph, transition.resource), transition.after);
        }
    }
    commandList.commitBarriers();
    commandList.setEnableAutomaticBarriers(false);

    for (std::uint32_t i = passGroup.firstPass; i < passGroup.firstPass + passGroup.passCount; ++i)
    {
        const RdgPassId id = compiled.passes[i];
        const RdgPass& pass = graph.GetPasses()[ToIndex(id)];
        const bool isAutomatic = HasFlag(pass.flags, RdgPassFlags::AutomaticBarriers);
        commandList.beginMarker(pass.name);
        if (isAutomatic)
        {
            // Otherwise NVRHI would not check again the bindings that it already has.
            commandList.clearState();
            commandList.setEnableAutomaticBarriers(true);
        }
        if (pass.function)
        {
            const RdgPassContext context(commandList, graph, id, transients, passFramebuffers[i]);
            pass.function(context);
        }
        commandList.setEnableAutomaticBarriers(false);
        commandList.endMarker();
    }
    if (timer != nullptr)
    {
        timer->EndGroup(commandList);
    }
    // Ends the render pass: the next group may dispatch or copy without any barrier that would do it. Also after a
    // compute group: NVRHI compares the bindings of a meshlet draw with those of the last dispatch and, if they are
    // the same, binds none, which hangs the GPU (vulkan-meshlets.cpp, setMeshletState).
    commandList.clearState();
}

void RdgExecutor::Impl::RecordFinalStates(const RenderGraph& graph, const RdgCompiledGraph& compiled,
                                          nvrhi::ICommandList& commandList) const
{
    const std::span<const RdgResource> resources = graph.GetResources();

    // The store of a read-only depth attachment (see RdgCompiler) also has to be covered for what takes an
    // imported texture out of DepthRead after the last group: the transitions below, the ones of NVRHI when
    // the list closes and the ones of the caller.
    const bool storesImportedDepth = std::any_of(compiled.passes.begin(), compiled.passes.end(), [&](RdgPassId id) {
        const RdgDepthAttachment& depth = graph.GetPasses()[ToIndex(id)].depth;
        return depth.texture != RdgTextureId::Invalid && depth.isReadOnly &&
               resources[ToIndex(depth.texture)].IsImported();
    });
    if (storesImportedDepth)
    {
        rhi::FullBarrier::Record(commandList);
    }

    for (std::uint32_t i = 0; i < resources.size(); ++i)
    {
        const RdgResource& resource = resources[i];
        const RdgExternalStates& states = resource.externalStates;
        if (!resource.IsImported() || states.after == ResourceStates::Unknown)
        {
            continue;
        }
        const bool isUnused = !compiled.lifetimes[i].IsUsed();
        if (resource.type == RdgResourceType::Texture)
        {
            if (isUnused)
            {
                commandList.beginTrackingTextureState(resource.externalTexture, nvrhi::AllSubresources,
                                                      states.before);
            }
            SetTextureState(commandList, *resource.externalTexture, resource, nvrhi::AllSubresources,
                            states.after);
        }
        else
        {
            if (isUnused)
            {
                commandList.beginTrackingBufferState(resource.externalBuffer, states.before);
            }
            commandList.setBufferState(resource.externalBuffer, states.after);
        }
    }
    commandList.commitBarriers();
}

RdgExecutor::RdgExecutor(rhi::Device& device, TransientResourcePool& pool, RdgGpuTimer* timer)
    : m_impl(std::make_unique<Impl>(device, pool, timer))
{
}

RdgExecutor::~RdgExecutor() = default;

bool RdgExecutor::Execute(const RenderGraph& graph, const RdgCompiledGraph& compiled,
                          nvrhi::ICommandList& commandList)
{
    Impl& impl = *m_impl;
    ++impl.graphCount;
    const bool isPrepared = impl.Prepare(graph, compiled);
    if (isPrepared)
    {
        impl.SortResources(compiled);
        const BarrierRestorer restorer(commandList);
        if (impl.timer != nullptr)
        {
            impl.timer->BeginGraph();
        }
        for (std::uint32_t group = 0; group < compiled.groups.size(); ++group)
        {
            impl.RecordGroup(graph, compiled, group, commandList);
        }
        commandList.setEnableAutomaticBarriers(true);
        impl.RecordFinalStates(graph, compiled, commandList);
    }

    const std::uint64_t retained = GetTransientRetainedGraphs();
    std::erase_if(impl.framebuffers, [&](const CachedFramebuffer& cached) {
        return impl.graphCount - cached.lastUsed > retained;
    });
    // The pool keeps them.
    impl.transients.clear();
    impl.results.clear();
    return isPrepared;
}

void RdgExecutor::ReleaseFramebuffers()
{
    m_impl->framebuffers.clear();
}

} // namespace reality::rendercore
