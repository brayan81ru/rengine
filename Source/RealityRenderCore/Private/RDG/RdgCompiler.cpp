#include <RealityRenderCore/RDG/RdgCompiler.h>

#include "RdgSubresources.h"

#include <RealityCore/Assert/Assert.h>
#include <RealityRenderCore/RDG/RdgAccessRules.h>
#include <RealityRenderCore/RDG/RdgCompileOptions.h>
#include <RealityRenderCore/RDG/RdgCompiledGraph.h>
#include <RealityRenderCore/RDG/RenderGraph.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <tuple>
#include <vector>

namespace reality::rendercore
{

namespace
{

using nvrhi::ResourceStates;

constexpr std::uint32_t kNone = 0xFFFFFFFF;

// What the passes of one group do with one subresource.
struct Use
{
    std::uint32_t group;
    std::uint32_t resource;
    std::uint32_t subresource; // Index among the ones of the whole graph.
    std::uint32_t mip;
    std::uint32_t slice;
    ResourceStates states;
    bool isWrite;
    bool isClear;
    bool isAutomatic; // Of a pass with AutomaticBarriers.
    bool isReadOnlyDepth; // As an attachment.
    std::uint32_t next; // Next use of the same subresource.
};

struct Subresource
{
    // Dependencies.
    std::uint32_t lastWriter = kNone;
    std::uint32_t firstReader = kNone; // In Impl::readers.
    // Uses and states.
    std::uint32_t lastUse = kNone;
    ResourceStates states = ResourceStates::Unknown;
    bool isSeen = false;
    bool isUnknown = false;
    bool wasWritten = false; // By its last use.
    bool wasDepthStored = false; // By its last use, as a read-only depth attachment.
    // Culling and validation.
    bool isNeeded = false;
    bool hasContents = false;
    // Merging: what the passes of the group being formed do with it. Only of the group openGroup.
    std::uint32_t openGroup = kNone;
    ResourceStates openStates = ResourceStates::Unknown;
    bool isOpenWrite = false;
    bool isOpenAttachment = false; // Written as an attachment.
};

struct Reader
{
    std::uint32_t pass;
    std::uint32_t next;
};

bool Has(ResourceStates states, ResourceStates flags) noexcept
{
    return (states & flags) == flags;
}

bool IsAttachmentWrite(RdgAccess access) noexcept
{
    return access == RdgAccess::ColorWrite || access == RdgAccess::DepthWrite;
}

ResourceStates StatesOf(const RdgResource& resource, RdgAccess access) noexcept
{
    return RdgAccessRules::ToStates(
        access, resource.type == RdgResourceType::Texture ? resource.texture.format : nvrhi::Format::UNKNOWN);
}

// Whether a pass may share its render pass with others.
bool IsMergeable(const RdgPass& pass) noexcept
{
    return pass.kind == RdgPassKind::Raster && !HasFlag(pass.flags, RdgPassFlags::NeverMerge) &&
           !HasFlag(pass.flags, RdgPassFlags::AutomaticBarriers) &&
           (pass.colorCount > 0 || pass.depth.texture != RdgTextureId::Invalid);
}

bool HaveSameAttachments(const RenderGraph& graph, const RdgPass& a, const RdgPass& b) noexcept
{
    const auto formatOf = [&graph](const RdgColorAttachment& color) {
        return color.format != nvrhi::Format::UNKNOWN ? color.format
                                                      : graph.GetResources()[ToIndex(color.texture)].texture.format;
    };
    const auto colorsOfA = graph.GetColorAttachments(a);
    const auto colorsOfB = graph.GetColorAttachments(b);
    if (!std::equal(colorsOfA.begin(), colorsOfA.end(), colorsOfB.begin(), colorsOfB.end(),
                    [&](const RdgColorAttachment& x, const RdgColorAttachment& y) {
                        return x.texture == y.texture && x.mipLevel == y.mipLevel && x.firstSlice == y.firstSlice &&
                               x.sliceCount == y.sliceCount && formatOf(x) == formatOf(y);
                    }))
    {
        return false;
    }
    if (a.depth.texture != b.depth.texture)
    {
        return false;
    }
    return a.depth.texture == RdgTextureId::Invalid ||
           (a.depth.mipLevel == b.depth.mipLevel && a.depth.firstSlice == b.depth.firstSlice &&
            a.depth.sliceCount == b.depth.sliceCount && a.depth.isReadOnly == b.depth.isReadOnly);
}

bool ClearsAnything(const RenderGraph& graph, const RdgPass& pass) noexcept
{
    const auto colors = graph.GetColorAttachments(pass);
    return std::any_of(colors.begin(), colors.end(),
                       [](const RdgColorAttachment& color) { return color.load == RdgLoad::Clear; }) ||
           (pass.depth.texture != RdgTextureId::Invalid && pass.depth.load == RdgLoad::Clear);
}

} // namespace

struct RdgCompiler::Impl
{
    std::vector<std::uint32_t> firstSubresource; // Of each resource.
    std::vector<Subresource> subresources;
    std::vector<std::uint8_t> isAlive; // Of each pass.
    std::vector<Reader> readers;
    std::vector<Use> uses; // Grouped by group.
    std::vector<RdgTransition> pending;
    // Ordering.
    std::vector<std::uint32_t> waiting;     // Of each pass: dependencies that have not been ordered yet.
    std::vector<RdgDependency> successors;  // The dependencies, sorted by before.
    std::vector<std::uint32_t> ready;       // Passes that can go next, in declaration order.

    void Initialize(const RenderGraph& graph);
    void CheckContents(const RenderGraph& graph);
    void Cull(const RenderGraph& graph, const RdgCompileOptions& options);
    void AddDependencies(const RenderGraph& graph, RdgCompiledGraph& result);
    void Order(const RenderGraph& graph, const RdgCompileOptions& options, RdgCompiledGraph& result);
    bool CanJoin(const RenderGraph& graph, std::uint32_t pass, std::uint32_t first, std::uint32_t group);
    void AddToGroup(const RenderGraph& graph, std::uint32_t pass, std::uint32_t group);
    void CollectUses(const RenderGraph& graph, RdgCompiledGraph& result);
    void AddTransitions(const RenderGraph& graph, RdgCompiledGraph& result);
    void FlushTransitions(RdgCompiledGraph& result, std::uint32_t group);

    template <typename Function>
    void ForEach(const RenderGraph& graph, const RdgResourceAccess& access, Function&& function)
    {
        const std::uint32_t first = firstSubresource[access.resource];
        ForEachSubresource(graph.GetResources()[access.resource], access.subresources,
                           [&](std::uint32_t index, std::uint32_t mip, std::uint32_t slice) {
                               function(subresources[first + index], first + index, mip, slice);
                           });
    }
};

void RdgCompiler::Impl::Initialize(const RenderGraph& graph)
{
    firstSubresource.clear();
    subresources.clear();
    for (const RdgResource& resource : graph.GetResources())
    {
        firstSubresource.push_back(static_cast<std::uint32_t>(subresources.size()));
        Subresource initial;
        initial.isNeeded = resource.IsImported();
        initial.hasContents = resource.IsImported();
        if (!resource.IsImported())
        {
            initial.states = RdgAccessRules::kDiscardedState;
        }
        else if (resource.externalStates.before != ResourceStates::Unknown)
        {
            initial.states = resource.externalStates.before;
        }
        else if (resource.externalTexture != nullptr)
        {
            initial.states = resource.externalTexture->getDesc().initialState;
        }
        else if (resource.externalBuffer != nullptr)
        {
            initial.states = resource.externalBuffer->getDesc().initialState;
        }
        else
        {
            // Of every TLAS outside of the command lists.
            initial.states = ResourceStates::AccelStructRead;
        }
        subresources.insert(subresources.end(), GetSubresourceCount(resource), initial);
    }
}

void RdgCompiler::Impl::CheckContents(const RenderGraph& graph)
{
    for (const RdgPass& pass : graph.GetPasses())
    {
        [[maybe_unused]] const bool hasTargets =
            pass.kind != RdgPassKind::Raster || pass.colorCount > 0 || pass.depth.texture != RdgTextureId::Invalid;
        REALITY_ASSERT(hasTargets);
        for (const RdgResourceAccess& access : graph.GetAccesses(pass))
        {
            const bool isWrite = IsWrite(access.access);
            ForEach(graph, access,
                    [&](Subresource& subresource, std::uint32_t, std::uint32_t, std::uint32_t) {
                        // Reads and writes with Keep need somebody to have written before.
                        [[maybe_unused]] const bool valid =
                            subresource.hasContents || (isWrite && access.load != RdgLoad::Keep);
                        REALITY_ASSERT(valid);
                        subresource.hasContents = subresource.hasContents || isWrite;
                    });
        }
    }
}

// Backwards, which is a valid order: the contents of each subresource are needed or not at each point.
void RdgCompiler::Impl::Cull(const RenderGraph& graph, const RdgCompileOptions& options)
{
    const std::span<const RdgPass> passes = graph.GetPasses();
    isAlive.assign(passes.size(), 0);
    for (std::size_t i = passes.size(); i-- > 0;)
    {
        const RdgPass& pass = passes[i];
        bool alive = !options.cullPasses || HasFlag(pass.flags, RdgPassFlags::NeverCull);
        for (const RdgResourceAccess& access : graph.GetAccesses(pass))
        {
            if (IsWrite(access.access))
            {
                ForEach(graph, access,
                        [&](const Subresource& subresource, std::uint32_t, std::uint32_t, std::uint32_t) {
                            alive = alive || subresource.isNeeded;
                        });
            }
        }
        if (!alive)
        {
            continue;
        }
        isAlive[i] = 1;
        for (const RdgResourceAccess& access : graph.GetAccesses(pass))
        {
            const bool isNeeded = !IsWrite(access.access) || access.load == RdgLoad::Keep;
            ForEach(graph, access,
                    [&](Subresource& subresource, std::uint32_t, std::uint32_t, std::uint32_t) {
                        subresource.isNeeded = isNeeded;
                    });
        }
    }
}

void RdgCompiler::Impl::AddDependencies(const RenderGraph& graph, RdgCompiledGraph& result)
{
    readers.clear();
    const std::span<const RdgPass> passes = graph.GetPasses();
    // In declaration order, which respects all of them.
    for (std::uint32_t pass = 0; pass < passes.size(); ++pass)
    {
        if (isAlive[pass] == 0)
        {
            continue;
        }
        const RdgPassId id = static_cast<RdgPassId>(pass);
        const auto depend = [&](std::uint32_t before) {
            if (before != kNone && before != pass)
            {
                result.dependencies.push_back({static_cast<RdgPassId>(before), id});
            }
        };
        for (const RdgResourceAccess& access : graph.GetAccesses(passes[pass]))
        {
            ForEach(graph, access,
                    [&](Subresource& subresource, std::uint32_t, std::uint32_t, std::uint32_t) {
                        depend(subresource.lastWriter);
                        if (!IsWrite(access.access))
                        {
                            readers.push_back({pass, subresource.firstReader});
                            subresource.firstReader = static_cast<std::uint32_t>(readers.size() - 1);
                            return;
                        }
                        for (std::uint32_t r = subresource.firstReader; r != kNone; r = readers[r].next)
                        {
                            depend(readers[r].pass);
                        }
                        subresource.lastWriter = pass;
                        subresource.firstReader = kNone;
                    });
        }
    }

    std::sort(result.dependencies.begin(), result.dependencies.end(),
              [](const RdgDependency& a, const RdgDependency& b) {
                  return std::tie(a.after, a.before) < std::tie(b.after, b.before);
              });
    result.dependencies.erase(std::unique(result.dependencies.begin(), result.dependencies.end()),
                              result.dependencies.end());
}

// Topological sort that prefers the passes that can be merged with the current group.
void RdgCompiler::Impl::Order(const RenderGraph& graph, const RdgCompileOptions& options, RdgCompiledGraph& result)
{
    const std::size_t passCount = graph.GetPasses().size();
    waiting.assign(passCount, 0);
    for (const RdgDependency& dependency : result.dependencies)
    {
        ++waiting[ToIndex(dependency.after)];
    }
    successors.assign(result.dependencies.begin(), result.dependencies.end());
    std::sort(successors.begin(), successors.end(),
              [](const RdgDependency& a, const RdgDependency& b) { return a.before < b.before; });

    ready.clear();
    for (std::uint32_t pass = 0; pass < passCount; ++pass)
    {
        if (isAlive[pass] != 0 && waiting[pass] == 0)
        {
            ready.push_back(pass);
        }
    }

    while (!ready.empty())
    {
        std::size_t chosen = 0;
        bool joins = false;
        if (options.mergePasses && !result.groups.empty())
        {
            const std::uint32_t first = ToIndex(result.passes[result.groups.back().firstPass]);
            const auto group = static_cast<std::uint32_t>(result.groups.size() - 1);
            for (std::size_t i = 0; i < ready.size() && !joins; ++i)
            {
                if (CanJoin(graph, ready[i], first, group))
                {
                    chosen = i;
                    joins = true;
                }
            }
        }

        const std::uint32_t pass = ready[chosen];
        ready.erase(ready.begin() + static_cast<std::ptrdiff_t>(chosen));
        if (joins)
        {
            ++result.groups.back().passCount;
        }
        else
        {
            RdgPassGroup group;
            group.firstPass = static_cast<std::uint32_t>(result.passes.size());
            group.passCount = 1;
            group.needsFullBarrier = result.groups.empty();
            result.groups.push_back(group);
        }
        result.passes.push_back(static_cast<RdgPassId>(pass));
        AddToGroup(graph, pass, static_cast<std::uint32_t>(result.groups.size() - 1));

        const RdgPassId id = static_cast<RdgPassId>(pass);
        for (auto next = std::lower_bound(successors.begin(), successors.end(), id,
                                          [](const RdgDependency& d, RdgPassId value) { return d.before < value; });
             next != successors.end() && next->before == id; ++next)
        {
            const std::uint32_t after = ToIndex(next->after);
            if (--waiting[after] == 0)
            {
                ready.insert(std::lower_bound(ready.begin(), ready.end(), after), after);
            }
        }
    }
}

// The rules of RdgPassGroup. first: the first pass of the group.
bool RdgCompiler::Impl::CanJoin(const RenderGraph& graph, std::uint32_t pass, std::uint32_t first,
                                std::uint32_t group)
{
    const RdgPass& leader = graph.GetPasses()[first];
    const RdgPass& candidate = graph.GetPasses()[pass];
    if (!IsMergeable(leader) || !IsMergeable(candidate) || !HaveSameAttachments(graph, leader, candidate) ||
        ClearsAnything(graph, candidate))
    {
        return false;
    }

    bool canJoin = true;
    for (const RdgResourceAccess& access : graph.GetAccesses(candidate))
    {
        const RdgResource& resource = graph.GetResources()[access.resource];
        const ResourceStates states = StatesOf(resource, access.access);
        ForEach(graph, access,
                [&](const Subresource& subresource, std::uint32_t, std::uint32_t, std::uint32_t) {
                    // Attachments written by both are covered by rasterization order.
                    if (subresource.openGroup != group ||
                        (IsAttachmentWrite(access.access) && subresource.isOpenAttachment))
                    {
                        return;
                    }
                    // Reads that can be combined share the transition at the start of the group.
                    canJoin = canJoin && !IsWrite(access.access) && !subresource.isOpenWrite &&
                              RdgAccessRules::CanCombine(subresource.openStates, states,
                                                         resource.type == RdgResourceType::Texture);
                });
    }
    return canJoin;
}

void RdgCompiler::Impl::AddToGroup(const RenderGraph& graph, std::uint32_t pass, std::uint32_t group)
{
    for (const RdgResourceAccess& access : graph.GetAccesses(graph.GetPasses()[pass]))
    {
        const ResourceStates states = StatesOf(graph.GetResources()[access.resource], access.access);
        const bool isWrite = IsWrite(access.access);
        ForEach(graph, access,
                [&](Subresource& subresource, std::uint32_t, std::uint32_t, std::uint32_t) {
                    if (subresource.openGroup != group)
                    {
                        subresource.openGroup = group;
                        subresource.openStates = states;
                        subresource.isOpenWrite = isWrite;
                        subresource.isOpenAttachment = IsAttachmentWrite(access.access);
                    }
                    else if (!subresource.isOpenWrite)
                    {
                        subresource.openStates = subresource.openStates | states;
                    }
                });
    }
}

void RdgCompiler::Impl::CollectUses(const RenderGraph& graph, RdgCompiledGraph& result)
{
    uses.clear();
    const std::span<const RdgResource> resources = graph.GetResources();
    for (std::uint32_t group = 0; group < result.groups.size(); ++group)
    {
        for (const RdgPassId id : result.GetPasses(result.groups[group]))
        {
            const RdgPass& pass = graph.GetPasses()[ToIndex(id)];
            const bool isAutomatic = HasFlag(pass.flags, RdgPassFlags::AutomaticBarriers);
            for (const RdgResourceAccess& access : graph.GetAccesses(pass))
            {
                const RdgResource& resource = resources[access.resource];
                const bool isTexture = resource.type == RdgResourceType::Texture;
                const ResourceStates states = StatesOf(resource, access.access);
                const bool isWrite = IsWrite(access.access);
                const bool isClear = isWrite && access.load == RdgLoad::Clear;
                const bool isReadOnlyDepth = access.access == RdgAccess::DepthRead;

                RdgLifetime& lifetime = result.lifetimes[access.resource];
                lifetime.firstGroup = std::min(lifetime.firstGroup, group);
                lifetime.lastGroup = group;

                ForEach(graph, access,
                        [&](Subresource& subresource, std::uint32_t index, std::uint32_t mip, std::uint32_t slice) {
                            const std::uint32_t last = subresource.lastUse;
                            if (last != kNone && uses[last].group == group)
                            {
                                Use& use = uses[last];
                                if (isWrite)
                                {
                                    use.states = states;
                                    use.isWrite = true;
                                    // Kept from the first pass of a merged group: only it may clear.
                                    use.isClear = use.isClear || isClear;
                                }
                                else if (!use.isWrite &&
                                         RdgAccessRules::CanCombine(use.states, states, isTexture))
                                {
                                    use.states = use.states | states;
                                }
                                use.isAutomatic = use.isAutomatic || isAutomatic;
                                use.isReadOnlyDepth = use.isReadOnlyDepth || isReadOnlyDepth;
                                return;
                            }
                            const auto added = static_cast<std::uint32_t>(uses.size());
                            uses.push_back({group, access.resource, index, mip, slice, states, isWrite, isClear,
                                            isAutomatic, isReadOnlyDepth, kNone});
                            if (last != kNone)
                            {
                                uses[last].next = added;
                            }
                            subresource.lastUse = added;
                        });
            }
        }
    }
}

void RdgCompiler::Impl::AddTransitions(const RenderGraph& graph, RdgCompiledGraph& result)
{
    pending.clear();
    std::uint32_t group = 0;
    for (const Use& use : uses)
    {
        for (; group < use.group; ++group)
        {
            FlushTransitions(result, group);
        }

        Subresource& subresource = subresources[use.subresource];
        const bool isTexture = graph.GetResources()[use.resource].type == RdgResourceType::Texture;
        const bool isFirst = !subresource.isSeen;
        ResourceStates before = subresource.isUnknown ? ResourceStates::Unknown : subresource.states;
        ResourceStates target = use.states;
        bool needsTransition = true;
        bool needsFullBarrier = false;

        if (use.isClear)
        {
            // The clear moves the subresource to CopyDest before the transitions of the group.
            if (!isFirst)
            {
                needsFullBarrier = subresource.wasWritten &&
                                   (subresource.isUnknown || subresource.states == ResourceStates::CopyDest);
                before = ResourceStates::CopyDest;
            }
        }
        else if (use.isWrite)
        {
            const bool isUav = Has(target, ResourceStates::UnorderedAccess);
            needsTransition = isFirst || subresource.isUnknown || subresource.states != target || isUav;
            needsFullBarrier = !needsTransition || (!isFirst && subresource.isUnknown && subresource.wasWritten &&
                                                    !isUav);
        }
        else
        {
            needsTransition = isFirst || subresource.isUnknown || subresource.wasWritten ||
                              !Has(subresource.states, target);
            if (needsTransition && !use.isAutomatic)
            {
                // The reads that follow share this transition.
                for (std::uint32_t next = use.next; next != kNone; next = uses[next].next)
                {
                    const Use& following = uses[next];
                    if (following.isWrite ||
                        !RdgAccessRules::CanCombine(target, following.states, isTexture))
                    {
                        break;
                    }
                    target = target | following.states;
                    if (following.isAutomatic)
                    {
                        break;
                    }
                }
            }
        }

        // NVRHI stores also the read-only depth attachments (storeOp has no other value in its Vulkan
        // backend), which Vulkan counts as a depth write, and its barriers out of DepthRead only have the
        // read access. So whatever comes next needs a full barrier, and so does such an attachment that
        // follows other uses without a transition, because its store would not wait for them.
        // Source: Vulkan specification, "Render Pass Store Operations".
        needsFullBarrier = needsFullBarrier || subresource.wasDepthStored ||
                           (use.isReadOnlyDepth && !isFirst && !needsTransition);

        if (needsFullBarrier)
        {
            result.groups[group].needsFullBarrier = true;
        }
        if (needsTransition)
        {
            pending.push_back({use.resource, nvrhi::TextureSubresourceSet(use.mip, 1, use.slice, 1), before, target});
            subresource.states = target;
        }
        subresource.isSeen = true;
        subresource.isUnknown = use.isAutomatic;
        subresource.wasWritten = use.isWrite;
        subresource.wasDepthStored = use.isReadOnlyDepth;
    }
    for (; group < result.groups.size(); ++group)
    {
        FlushTransitions(result, group);
    }
}

// Joins the transitions of single subresources into ranges: first slices, then mip levels.
void RdgCompiler::Impl::FlushTransitions(RdgCompiledGraph& result, std::uint32_t group)
{
    const auto key = [](const RdgTransition& t) {
        return std::make_tuple(t.resource, t.before, t.after, t.subresources.baseMipLevel,
                               t.subresources.baseArraySlice);
    };
    std::sort(pending.begin(), pending.end(),
              [&](const RdgTransition& a, const RdgTransition& b) { return key(a) < key(b); });

    const auto isSame = [](const RdgTransition& a, const RdgTransition& b) {
        return a.resource == b.resource && a.before == b.before && a.after == b.after;
    };
    std::size_t runs = 0;
    for (const RdgTransition& transition : pending)
    {
        if (runs > 0)
        {
            RdgTransition& run = pending[runs - 1];
            if (isSame(run, transition) && run.subresources.baseMipLevel == transition.subresources.baseMipLevel &&
                run.subresources.baseArraySlice + run.subresources.numArraySlices ==
                    transition.subresources.baseArraySlice)
            {
                ++run.subresources.numArraySlices;
                continue;
            }
        }
        pending[runs++] = transition;
    }

    RdgPassGroup& target = result.groups[group];
    target.firstTransition = static_cast<std::uint32_t>(result.transitions.size());
    for (std::size_t i = 0; i < runs; ++i)
    {
        const RdgTransition& run = pending[i];
        const auto previous = std::find_if(
            result.transitions.begin() + target.firstTransition, result.transitions.end(),
            [&](const RdgTransition& t) {
                return isSame(t, run) && t.subresources.baseArraySlice == run.subresources.baseArraySlice &&
                       t.subresources.numArraySlices == run.subresources.numArraySlices &&
                       t.subresources.baseMipLevel + t.subresources.numMipLevels == run.subresources.baseMipLevel;
            });
        if (previous != result.transitions.end())
        {
            ++previous->subresources.numMipLevels;
        }
        else
        {
            result.transitions.push_back(run);
        }
    }
    target.transitionCount = static_cast<std::uint32_t>(result.transitions.size()) - target.firstTransition;
    pending.clear();
}

RdgCompiler::RdgCompiler()
    : m_impl(std::make_unique<Impl>())
{
}

RdgCompiler::~RdgCompiler() = default;

void RdgCompiler::Compile(const RenderGraph& graph, const RdgCompileOptions& options, RdgCompiledGraph& result)
{
    result.passes.clear();
    result.groups.clear();
    result.transitions.clear();
    result.dependencies.clear();
    result.lifetimes.assign(graph.GetResources().size(), RdgLifetime{});

    m_impl->Initialize(graph);
    m_impl->CheckContents(graph);
    m_impl->Cull(graph, options);

    m_impl->AddDependencies(graph, result);
    m_impl->Order(graph, options, result);
    result.culledPassCount = static_cast<std::uint32_t>(graph.GetPasses().size() - result.passes.size());

    m_impl->CollectUses(graph, result);
    m_impl->AddTransitions(graph, result);
}

} // namespace reality::rendercore
