#include <RealityRenderCore/Shaders/PipelineLibrary.h>

#include "RenderCoreLogCategories.h"
#include "Shaders/PipelineBuilder.h"
#include "Shaders/PipelineCompileQueue.h"
#include "Shaders/PipelineRequestEquality.h"

#include <RealityCore/Assert/Assert.h>
#include <RealityCore/CVar/CVar.h>
#include <RealityCore/Log/Log.h>
#include <RealityCore/Threading/ThreadPool.h>
#include <RealityRenderCore/Shaders/ComputePipelineRequest.h>
#include <RealityRenderCore/Shaders/GraphicsPipelineRequest.h>
#include <RealityRenderCore/Shaders/MeshletPipelineRequest.h>
#include <RealityRenderCore/Shaders/PipelineCreationMode.h>
#include <RealityRenderCore/Shaders/ShaderKey.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <mutex>
#include <optional>
#include <set>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <variant>
#include <vector>

namespace reality::rendercore
{

namespace
{

// Defined here because it is of the pipelines; whoever starts the game is who reads it.
core::CVar<std::int32_t> CVarCreationMode("r.Pipelines.CreationMode",
                                          static_cast<std::int32_t>(PipelineCreationMode::Precompile),
                                          "0: compiled before the game starts. 1: in background while it runs.",
                                          core::CVarFlags::None, {.m_min = 0, .m_max = 1});

core::CVar<std::int32_t> CVarLoadingWorkers("r.Pipelines.LoadingWorkers", 0,
                                            "Workers that create pipelines at once while loading. 0: all but one.",
                                            core::CVarFlags::None, {.m_min = 0});

core::CVar<std::int32_t> CVarPlayingWorkers("r.Pipelines.PlayingWorkers", 0,
                                            "Workers that create pipelines at once while playing. 0: a quarter.",
                                            core::CVarFlags::None, {.m_min = 0});

// automatic: what 0 means. At least one, and never more than there are.
std::uint32_t WorkerLimit(std::int32_t value, std::uint32_t automatic, std::uint32_t workers)
{
    const std::uint32_t wanted = value > 0 ? static_cast<std::uint32_t>(value) : automatic;
    return std::clamp(wanted, std::uint32_t{1}, std::max(workers, std::uint32_t{1}));
}

bool Uses(const GraphicsPipelineRequest& request, const ShaderKey& key)
{
    return request.vertexShader == key || request.pixelShader == key;
}

bool Uses(const ComputePipelineRequest& request, const ShaderKey& key)
{
    return request.shader == key;
}

bool Uses(const MeshletPipelineRequest& request, const ShaderKey& key)
{
    return request.amplificationShader == key || request.meshShader == key || request.pixelShader == key;
}

std::string Describe(const GraphicsPipelineRequest& request)
{
    return "graphics pipeline of " + request.vertexShader.ToString() + " and " +
           (request.pixelShader ? request.pixelShader->ToString() : std::string("no pixel shader"));
}

std::string Describe(const ComputePipelineRequest& request)
{
    return "compute pipeline of " + request.shader.ToString();
}

std::string Describe(const MeshletPipelineRequest& request)
{
    const std::string amplification =
        request.amplificationShader ? request.amplificationShader->ToString() + ", " : std::string();
    return "meshlet pipeline of " + amplification + request.meshShader.ToString() + " and " +
           (request.pixelShader ? request.pixelShader->ToString() : std::string("no pixel shader"));
}

// What makes it possible to draw with one pipeline in the place of another without changing the state.
[[maybe_unused]] bool CanReplace(const GraphicsPipelineRequest& fallback, const GraphicsPipelineRequest& request)
{
    return std::equal(fallback.bindingLayouts.begin(), fallback.bindingLayouts.end(),
                      request.bindingLayouts.begin(), request.bindingLayouts.end()) &&
           fallback.inputLayout == request.inputLayout && fallback.primitiveType == request.primitiveType &&
           fallback.framebufferInfo == request.framebufferInfo;
}

} // namespace

struct PipelineLibrary::Impl
{
    // One creation. Whoever runs it writes result, and puts the pipeline in finished.
    template <typename Handle>
    struct Job
    {
        PipelineBuildResult<Handle> result{};
        PipelineCompileQueue::JobId id = 0; // 0: done by the calling thread.
    };

    template <typename Desc, typename Handle>
    struct Pipeline
    {
        Desc request{}; // Never changes: workers read it.
        Handle handle{};
        PipelineStatus status = PipelineStatus::Pending;
        PipelineUrgency urgency = PipelineUrgency::Predicted;
        std::unique_ptr<Job<Handle>> job{}; // Null if nothing is being created.
        bool isStale = false;               // A shader changed after the job may have loaded it.
        bool isCounted = false;             // As known or compiled.
    };

    // entries: by id, each one apart, so that workers keep their address while more are added.
    template <typename Desc, typename Handle>
    struct Pipelines
    {
        std::vector<std::unique_ptr<Pipeline<Desc, Handle>>> entries{};
        std::unordered_multimap<std::size_t, std::size_t> byHash{}; // PipelineRequestEquality::Hash to id.
    };

    using Graphics = Pipeline<GraphicsPipelineRequest, nvrhi::GraphicsPipelineHandle>;
    using Compute = Pipeline<ComputePipelineRequest, nvrhi::ComputePipelineHandle>;
    using Meshlet = Pipeline<MeshletPipelineRequest, nvrhi::MeshletPipelineHandle>;
    using Finished = std::variant<Graphics*, Compute*, Meshlet*>;

    Impl(rhi::Device& device, ShaderLibrary& shaders, core::ThreadPool* usedWorkers)
        : builder(device, shaders)
        , workers(usedWorkers)
    {
        if (workers != nullptr)
        {
            queue.emplace(*workers);
            SetPlaying(false);
        }
    }

    void SetPlaying(bool isPlaying)
    {
        if (!queue)
        {
            return;
        }
        const std::uint32_t count = workers->GetWorkerCount();
        queue->SetWorkerLimit(isPlaying ? WorkerLimit(CVarPlayingWorkers.Get(), count / 4, count)
                                        : WorkerLimit(CVarLoadingWorkers.Get(), count - 1, count));
    }

    void AddFinished(Finished pipeline)
    {
        const std::scoped_lock lock(finishedMutex);
        finished.push_back(pipeline);
    }

    // In the queue, or right away without workers, and then nobody puts it in finished. pipeline must have no job.
    template <typename Entry>
    void Start(Entry& pipeline, bool isQueued);

    // Takes the result of a job that has ended.
    template <typename Entry>
    void Adopt(Entry& pipeline);

    // Adopts all that has finished, and starts again what is stale.
    void Drain();

    // Blocks until a pipeline that was never created has been.
    template <typename Entry>
    void Complete(Entry& pipeline);

    template <typename Entry>
    void Raise(Entry& pipeline, PipelineUrgency urgency);

    template <typename Desc, typename Handle>
    std::size_t Find(Pipelines<Desc, Handle>& pipelines, const Desc& request, PipelineUrgency urgency, bool isNow);

    template <typename Entry>
    void Recreate(Entry& pipeline, std::span<const ShaderKey> shaders);

    PipelineProgress::Group& GroupOf(PipelineUrgency urgency)
    {
        return progress.groups[static_cast<std::size_t>(urgency)];
    }

    // Calls function with every pipeline, of all the kinds.
    template <typename Function>
    void ForEach(Function&& function)
    {
        for (const auto& pipeline : graphics.entries)
        {
            function(*pipeline);
        }
        for (const auto& pipeline : compute.entries)
        {
            function(*pipeline);
        }
        for (const auto& pipeline : meshlet.entries)
        {
            function(*pipeline);
        }
    }

    PipelineBuilder builder;
    core::ThreadPool* workers;
    Pipelines<GraphicsPipelineRequest, nvrhi::GraphicsPipelineHandle> graphics{};
    Pipelines<ComputePipelineRequest, nvrhi::ComputePipelineHandle> compute{};
    Pipelines<MeshletPipelineRequest, nvrhi::MeshletPipelineHandle> meshlet{};
    PipelineLibraryStats stats{};
    PipelineProgress progress{};
    std::unordered_set<std::uint64_t> knownKeys{};
    std::set<std::uint64_t> keys{}; // The known ones and those created.
    std::mutex finishedMutex{};     // Protects finished.
    std::vector<Finished> finished{};
    std::optional<PipelineCompileQueue> queue{}; // Last: its jobs use the rest.
};

template <typename Entry>
void PipelineLibrary::Impl::Start(Entry& pipeline, bool isQueued)
{
    using Handle = decltype(Entry::handle);
    REALITY_ASSERT(pipeline.job == nullptr);
    auto job = std::make_unique<Job<Handle>>();
    if (isQueued)
    {
        // The request and the job stay where they are until the job has completed.
        job->id = queue->Submit(
            [this, entry = &pipeline, result = &job->result]
            {
                *result = builder.Build(entry->request);
                AddFinished(entry);
            },
            pipeline.urgency);
    }
    else
    {
        job->result = builder.Build(pipeline.request);
    }
    pipeline.job = std::move(job);
    ++stats.pendingCount;
}

template <typename Entry>
void PipelineLibrary::Impl::Adopt(Entry& pipeline)
{
    PipelineBuildResult<decltype(Entry::handle)>& result = pipeline.job->result;
    PipelineProgress::Group& group = GroupOf(pipeline.urgency);
    stats.creationMilliseconds += result.milliseconds;
    --stats.pendingCount;
    if (pipeline.status == PipelineStatus::Pending)
    {
        ++group.finished;
    }
    if (result.reason.empty())
    {
        if (pipeline.status == PipelineStatus::Failed)
        {
            --stats.failedCount;
            --group.failed;
        }
        if (pipeline.status != PipelineStatus::Ready)
        {
            ++stats.readyCount;
        }
        pipeline.status = PipelineStatus::Ready;
        pipeline.handle = std::move(result.handle);
        if (!std::exchange(pipeline.isCounted, true))
        {
            ++(knownKeys.contains(result.key.value) ? progress.known : progress.compiled);
        }
        if (keys.insert(result.key.value).second)
        {
            ++stats.newKeyCount;
        }
    }
    else if (pipeline.status == PipelineStatus::Ready)
    {
        REALITY_LOG(LogRenderCore, Error, "The {} cannot be recreated, the previous one stays: {}",
                    Describe(pipeline.request), result.reason);
    }
    else
    {
        if (pipeline.status == PipelineStatus::Pending)
        {
            ++stats.failedCount;
            ++group.failed;
        }
        pipeline.status = PipelineStatus::Failed;
        REALITY_LOG(LogRenderCore, Error, "The {} cannot be created: {}", Describe(pipeline.request),
                    result.reason);
    }
    pipeline.job.reset();
}

void PipelineLibrary::Impl::Drain()
{
    std::vector<Finished> taken;
    {
        const std::scoped_lock lock(finishedMutex);
        taken.swap(finished);
    }
    for (const Finished& one : taken)
    {
        std::visit(
            [this](auto* pipeline)
            {
                Adopt(*pipeline);
                if (std::exchange(pipeline->isStale, false))
                {
                    Start(*pipeline, true);
                }
            },
            one);
    }
}

template <typename Entry>
void PipelineLibrary::Impl::Complete(Entry& pipeline)
{
    while (pipeline.status == PipelineStatus::Pending)
    {
        REALITY_ASSERT(pipeline.job != nullptr);
        queue->Wait(pipeline.job->id);
        Drain();
    }
}

template <typename Entry>
void PipelineLibrary::Impl::Raise(Entry& pipeline, PipelineUrgency urgency)
{
    if (urgency >= pipeline.urgency)
    {
        return;
    }
    PipelineProgress::Group& from = GroupOf(pipeline.urgency);
    PipelineProgress::Group& to = GroupOf(urgency);
    const auto move = [](std::uint32_t& source, std::uint32_t& target)
    {
        --source;
        ++target;
    };
    move(from.requested, to.requested);
    if (pipeline.status != PipelineStatus::Pending)
    {
        move(from.finished, to.finished);
    }
    if (pipeline.status == PipelineStatus::Failed)
    {
        move(from.failed, to.failed);
    }
    pipeline.urgency = urgency;
    if (pipeline.job != nullptr && pipeline.job->id != 0)
    {
        queue->Raise(pipeline.job->id, urgency);
    }
}

template <typename Desc, typename Handle>
std::size_t PipelineLibrary::Impl::Find(Pipelines<Desc, Handle>& pipelines, const Desc& request,
                                        PipelineUrgency urgency, bool isNow)
{
    const std::size_t hash = PipelineRequestEquality::Hash(request);
    const auto [first, last] = pipelines.byHash.equal_range(hash);
    for (auto candidate = first; candidate != last; ++candidate)
    {
        Pipeline<Desc, Handle>& pipeline = *pipelines.entries[candidate->second];
        if (PipelineRequestEquality::AreEqual(pipeline.request, request))
        {
            Raise(pipeline, urgency);
            if (isNow)
            {
                Complete(pipeline);
            }
            return candidate->second;
        }
    }

    const std::size_t index = pipelines.entries.size();
    pipelines.entries.push_back(std::make_unique<Pipeline<Desc, Handle>>());
    pipelines.byHash.emplace(hash, index);
    Pipeline<Desc, Handle>& pipeline = *pipelines.entries.back();
    pipeline.request = request;
    pipeline.urgency = urgency;
    ++GroupOf(urgency).requested;
    const bool isQueued = !isNow && queue.has_value();
    Start(pipeline, isQueued);
    if (!isQueued)
    {
        Adopt(pipeline);
    }
    return index;
}

template <typename Entry>
void PipelineLibrary::Impl::Recreate(Entry& pipeline, std::span<const ShaderKey> shaders)
{
    if (std::none_of(shaders.begin(), shaders.end(),
                     [&](const ShaderKey& key) { return Uses(pipeline.request, key); }))
    {
        return;
    }
    if (pipeline.job != nullptr)
    {
        pipeline.isStale = true;
        return;
    }
    Start(pipeline, queue.has_value());
    if (!queue)
    {
        // It is done, and Update adopts it as any other.
        AddFinished(&pipeline);
    }
}

PipelineLibrary::PipelineLibrary(rhi::Device& device, ShaderLibrary& shaders)
    : m_impl(std::make_unique<Impl>(device, shaders, nullptr))
{
}

PipelineLibrary::PipelineLibrary(rhi::Device& device, ShaderLibrary& shaders, core::ThreadPool& workers)
    : m_impl(std::make_unique<Impl>(device, shaders, &workers))
{
}

// The queue goes first: it drops what has not started and waits for the rest.
PipelineLibrary::~PipelineLibrary() = default;

GraphicsPipelineId PipelineLibrary::Request(const GraphicsPipelineRequest& request, PipelineUrgency urgency)
{
    return static_cast<GraphicsPipelineId>(m_impl->Find(m_impl->graphics, request, urgency, false));
}

ComputePipelineId PipelineLibrary::Request(const ComputePipelineRequest& request, PipelineUrgency urgency)
{
    return static_cast<ComputePipelineId>(m_impl->Find(m_impl->compute, request, urgency, false));
}

MeshletPipelineId PipelineLibrary::Request(const MeshletPipelineRequest& request, PipelineUrgency urgency)
{
    return static_cast<MeshletPipelineId>(m_impl->Find(m_impl->meshlet, request, urgency, false));
}

GraphicsPipelineId PipelineLibrary::RequestNow(const GraphicsPipelineRequest& request)
{
    return static_cast<GraphicsPipelineId>(
        m_impl->Find(m_impl->graphics, request, PipelineUrgency::Required, true));
}

ComputePipelineId PipelineLibrary::RequestNow(const ComputePipelineRequest& request)
{
    return static_cast<ComputePipelineId>(m_impl->Find(m_impl->compute, request, PipelineUrgency::Required, true));
}

MeshletPipelineId PipelineLibrary::RequestNow(const MeshletPipelineRequest& request)
{
    return static_cast<MeshletPipelineId>(m_impl->Find(m_impl->meshlet, request, PipelineUrgency::Required, true));
}

PipelineStatus PipelineLibrary::GetStatus(MeshletPipelineId id) const noexcept
{
    REALITY_ASSERT(ToIndex(id) < m_impl->meshlet.entries.size());
    return m_impl->meshlet.entries[ToIndex(id)]->status;
}

nvrhi::IMeshletPipeline* PipelineLibrary::Get(MeshletPipelineId id) const noexcept
{
    REALITY_ASSERT(ToIndex(id) < m_impl->meshlet.entries.size());
    const Impl::Meshlet& pipeline = *m_impl->meshlet.entries[ToIndex(id)];
    return pipeline.status == PipelineStatus::Ready ? pipeline.handle.Get() : nullptr;
}

void PipelineLibrary::Update()
{
    if (m_impl->stats.pendingCount != 0)
    {
        m_impl->Drain();
    }
}

void PipelineLibrary::WaitAll()
{
    // Drain may start a creation again.
    while (m_impl->stats.pendingCount != 0)
    {
        m_impl->ForEach(
            [this](auto& pipeline)
            {
                if (pipeline.job != nullptr && pipeline.job->id != 0)
                {
                    m_impl->queue->Wait(pipeline.job->id);
                }
            });
        m_impl->Drain();
    }
}

void PipelineLibrary::Raise(GraphicsPipelineId id, PipelineUrgency urgency)
{
    REALITY_ASSERT(ToIndex(id) < m_impl->graphics.entries.size());
    m_impl->Raise(*m_impl->graphics.entries[ToIndex(id)], urgency);
}

void PipelineLibrary::Raise(ComputePipelineId id, PipelineUrgency urgency)
{
    REALITY_ASSERT(ToIndex(id) < m_impl->compute.entries.size());
    m_impl->Raise(*m_impl->compute.entries[ToIndex(id)], urgency);
}

void PipelineLibrary::Raise(MeshletPipelineId id, PipelineUrgency urgency)
{
    REALITY_ASSERT(ToIndex(id) < m_impl->meshlet.entries.size());
    m_impl->Raise(*m_impl->meshlet.entries[ToIndex(id)], urgency);
}

void PipelineLibrary::SetPlaying(bool isPlaying)
{
    m_impl->SetPlaying(isPlaying);
}

void PipelineLibrary::SetKnownKeys(std::span<const std::uint64_t> keys)
{
    m_impl->knownKeys.insert(keys.begin(), keys.end());
    m_impl->keys.insert(keys.begin(), keys.end());
}

std::vector<std::uint64_t> PipelineLibrary::GetKeys() const
{
    return {m_impl->keys.begin(), m_impl->keys.end()};
}

PipelineProgress PipelineLibrary::GetProgress() const noexcept
{
    return m_impl->progress;
}

void PipelineLibrary::Recreate(std::span<const ShaderKey> shaders)
{
    m_impl->ForEach([&](auto& pipeline) { m_impl->Recreate(pipeline, shaders); });
}

PipelineStatus PipelineLibrary::GetStatus(GraphicsPipelineId id) const noexcept
{
    REALITY_ASSERT(ToIndex(id) < m_impl->graphics.entries.size());
    return m_impl->graphics.entries[ToIndex(id)]->status;
}

PipelineStatus PipelineLibrary::GetStatus(ComputePipelineId id) const noexcept
{
    REALITY_ASSERT(ToIndex(id) < m_impl->compute.entries.size());
    return m_impl->compute.entries[ToIndex(id)]->status;
}

nvrhi::IGraphicsPipeline* PipelineLibrary::Get(GraphicsPipelineId id) const noexcept
{
    REALITY_ASSERT(ToIndex(id) < m_impl->graphics.entries.size());
    const Impl::Graphics& pipeline = *m_impl->graphics.entries[ToIndex(id)];
    return pipeline.status == PipelineStatus::Ready ? pipeline.handle.Get() : nullptr;
}

nvrhi::IComputePipeline* PipelineLibrary::Get(ComputePipelineId id) const noexcept
{
    REALITY_ASSERT(ToIndex(id) < m_impl->compute.entries.size());
    const Impl::Compute& pipeline = *m_impl->compute.entries[ToIndex(id)];
    return pipeline.status == PipelineStatus::Ready ? pipeline.handle.Get() : nullptr;
}

nvrhi::IGraphicsPipeline* PipelineLibrary::Get(GraphicsPipelineId id, GraphicsPipelineId fallback) const noexcept
{
    if (nvrhi::IGraphicsPipeline* const pipeline = Get(id))
    {
        return pipeline;
    }
    REALITY_ASSERT(ToIndex(fallback) < m_impl->graphics.entries.size());
    REALITY_ASSERT(CanReplace(m_impl->graphics.entries[ToIndex(fallback)]->request, m_impl->graphics.entries[ToIndex(id)]->request));
    return Get(fallback);
}

PipelineLibraryStats PipelineLibrary::GetStats() const noexcept
{
    return m_impl->stats;
}

} // namespace reality::rendercore
