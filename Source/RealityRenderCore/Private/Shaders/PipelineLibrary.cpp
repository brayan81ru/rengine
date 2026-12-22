#include <RealityRenderCore/Shaders/PipelineLibrary.h>

#include "RenderCoreLogCategories.h"
#include "Shaders/PipelineBuilder.h"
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
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

namespace reality::rendercore
{

namespace
{

core::CVar<std::int32_t> CVarCreationMode("r.Pipelines.CreationMode",
                                          static_cast<std::int32_t>(PipelineCreationMode::Background),
                                          "0: pipelines are created when requested. 1: in workers.");

PipelineCreationMode GetCreationMode()
{
    return static_cast<PipelineCreationMode>(
        std::clamp(CVarCreationMode.Get(), static_cast<std::int32_t>(PipelineCreationMode::Immediate),
                   static_cast<std::int32_t>(PipelineCreationMode::Background)));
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
    // One creation. The worker writes result, and Update takes it once the task has completed.
    template <typename Handle>
    struct Job
    {
        PipelineBuildResult<Handle> result;
        core::TaskHandle task; // Not used if it was done by the calling thread.
        bool isDone = false;   // Done by the calling thread, without a task.
    };

    template <typename Desc, typename Handle>
    struct Pipeline
    {
        Desc request; // Never changes: workers read it.
        Handle handle;
        PipelineStatus status = PipelineStatus::Pending;
        std::unique_ptr<Job<Handle>> job; // Null if nothing is being created.
        bool isStale = false;             // A shader changed after the job may have loaded it.
    };

    // By id. Each one apart, so that workers keep their address while more are added.
    template <typename Desc, typename Handle>
    using Pipelines = std::vector<std::unique_ptr<Pipeline<Desc, Handle>>>;

    using Graphics = Pipeline<GraphicsPipelineRequest, nvrhi::GraphicsPipelineHandle>;
    using Compute = Pipeline<ComputePipelineRequest, nvrhi::ComputePipelineHandle>;
    using Meshlet = Pipeline<MeshletPipelineRequest, nvrhi::MeshletPipelineHandle>;

    Impl(rhi::Device& device, ShaderLibrary& shaders, core::ThreadPool* usedWorkers)
        : builder(device, shaders)
        , workers(usedWorkers)
    {
    }

    bool IsBackground() const { return workers != nullptr && GetCreationMode() == PipelineCreationMode::Background; }

    // By a worker, or right away if it is not in background. pipeline must have no job.
    template <typename Entry>
    void Start(Entry& pipeline, bool isBackground);

    // Takes the result of a job that has ended.
    template <typename Entry>
    void Adopt(Entry& pipeline);

    // Adopts it if it has ended. Starts the creation again if it is stale.
    template <typename Entry>
    void Advance(Entry& pipeline);

    // Blocks until a pipeline that was never created has been.
    template <typename Entry>
    void Complete(Entry& pipeline);

    template <typename Entry, typename Desc>
    std::size_t Find(std::vector<std::unique_ptr<Entry>>& pipelines, const Desc& request, bool isNow);

    template <typename Entry>
    void Recreate(Entry& pipeline, std::span<const ShaderKey> shaders);

    // Calls function with every pipeline, of all the kinds.
    template <typename Function>
    void ForEach(Function&& function)
    {
        for (const auto& pipeline : graphics)
        {
            function(*pipeline);
        }
        for (const auto& pipeline : compute)
        {
            function(*pipeline);
        }
        for (const auto& pipeline : meshlet)
        {
            function(*pipeline);
        }
    }

    PipelineBuilder builder;
    core::ThreadPool* workers;
    std::atomic<bool> isStopping{false};
    Pipelines<GraphicsPipelineRequest, nvrhi::GraphicsPipelineHandle> graphics;
    Pipelines<ComputePipelineRequest, nvrhi::ComputePipelineHandle> compute;
    Pipelines<MeshletPipelineRequest, nvrhi::MeshletPipelineHandle> meshlet;
    PipelineLibraryStats stats;
};

template <typename Entry>
void PipelineLibrary::Impl::Start(Entry& pipeline, bool isBackground)
{
    using Handle = decltype(Entry::handle);
    REALITY_ASSERT(pipeline.job == nullptr);
    auto job = std::make_unique<Job<Handle>>();
    if (isBackground)
    {
        // The request and the job stay where they are until the task has completed.
        job->task = workers->Submit(
            [this, request = &pipeline.request, result = &job->result]
            {
                if (!isStopping.load(std::memory_order_relaxed))
                {
                    *result = builder.Build(*request);
                }
            },
            core::TaskPriority::Background);
    }
    else
    {
        job->result = builder.Build(pipeline.request);
        job->isDone = true;
    }
    pipeline.job = std::move(job);
    ++stats.pendingCount;
}

template <typename Entry>
void PipelineLibrary::Impl::Adopt(Entry& pipeline)
{
    PipelineBuildResult<decltype(Entry::handle)>& result = pipeline.job->result;
    stats.creationMilliseconds += result.milliseconds;
    --stats.pendingCount;
    if (result.reason.empty())
    {
        if (pipeline.status == PipelineStatus::Failed)
        {
            --stats.failedCount;
        }
        if (pipeline.status != PipelineStatus::Ready)
        {
            ++stats.readyCount;
        }
        pipeline.status = PipelineStatus::Ready;
        pipeline.handle = std::move(result.handle);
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
        }
        pipeline.status = PipelineStatus::Failed;
        REALITY_LOG(LogRenderCore, Error, "The {} cannot be created: {}", Describe(pipeline.request),
                    result.reason);
    }
    pipeline.job.reset();
}

template <typename Entry>
void PipelineLibrary::Impl::Advance(Entry& pipeline)
{
    if (pipeline.job == nullptr || !(pipeline.job->isDone || workers->IsComplete(pipeline.job->task)))
    {
        return;
    }
    Adopt(pipeline);
    if (std::exchange(pipeline.isStale, false))
    {
        Start(pipeline, workers != nullptr);
    }
}

template <typename Entry>
void PipelineLibrary::Impl::Complete(Entry& pipeline)
{
    while (pipeline.status == PipelineStatus::Pending)
    {
        REALITY_ASSERT(pipeline.job != nullptr);
        if (!pipeline.job->isDone)
        {
            workers->Wait(pipeline.job->task);
        }
        Advance(pipeline);
    }
}

template <typename Entry, typename Desc>
std::size_t PipelineLibrary::Impl::Find(std::vector<std::unique_ptr<Entry>>& pipelines, const Desc& request,
                                        bool isNow)
{
    std::size_t index = 0;
    while (index < pipelines.size() && !PipelineRequestEquality::AreEqual(pipelines[index]->request, request))
    {
        ++index;
    }
    if (index == pipelines.size())
    {
        pipelines.push_back(std::make_unique<Entry>());
        Entry& pipeline = *pipelines.back();
        pipeline.request = request;
        const bool isBackground = !isNow && IsBackground();
        Start(pipeline, isBackground);
        if (!isBackground)
        {
            Adopt(pipeline);
        }
    }
    else if (isNow)
    {
        Complete(*pipelines[index]);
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
    }
    else
    {
        // Without workers it is done now, and Update adopts it as any other.
        Start(pipeline, workers != nullptr);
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

PipelineLibrary::~PipelineLibrary()
{
    // Tasks that have not started yet do nothing.
    m_impl->isStopping.store(true, std::memory_order_relaxed);
    m_impl->ForEach(
        [this](const auto& pipeline)
        {
            if (pipeline.job != nullptr && !pipeline.job->isDone)
            {
                m_impl->workers->Wait(pipeline.job->task);
            }
        });
}

GraphicsPipelineId PipelineLibrary::Request(const GraphicsPipelineRequest& request)
{
    return static_cast<GraphicsPipelineId>(m_impl->Find(m_impl->graphics, request, false));
}

ComputePipelineId PipelineLibrary::Request(const ComputePipelineRequest& request)
{
    return static_cast<ComputePipelineId>(m_impl->Find(m_impl->compute, request, false));
}

GraphicsPipelineId PipelineLibrary::RequestNow(const GraphicsPipelineRequest& request)
{
    return static_cast<GraphicsPipelineId>(m_impl->Find(m_impl->graphics, request, true));
}

ComputePipelineId PipelineLibrary::RequestNow(const ComputePipelineRequest& request)
{
    return static_cast<ComputePipelineId>(m_impl->Find(m_impl->compute, request, true));
}

MeshletPipelineId PipelineLibrary::Request(const MeshletPipelineRequest& request)
{
    return static_cast<MeshletPipelineId>(m_impl->Find(m_impl->meshlet, request, false));
}

MeshletPipelineId PipelineLibrary::RequestNow(const MeshletPipelineRequest& request)
{
    return static_cast<MeshletPipelineId>(m_impl->Find(m_impl->meshlet, request, true));
}

PipelineStatus PipelineLibrary::GetStatus(MeshletPipelineId id) const noexcept
{
    REALITY_ASSERT(ToIndex(id) < m_impl->meshlet.size());
    return m_impl->meshlet[ToIndex(id)]->status;
}

nvrhi::IMeshletPipeline* PipelineLibrary::Get(MeshletPipelineId id) const noexcept
{
    REALITY_ASSERT(ToIndex(id) < m_impl->meshlet.size());
    const Impl::Meshlet& pipeline = *m_impl->meshlet[ToIndex(id)];
    return pipeline.status == PipelineStatus::Ready ? pipeline.handle.Get() : nullptr;
}

void PipelineLibrary::Update()
{
    if (m_impl->stats.pendingCount == 0)
    {
        return;
    }
    m_impl->ForEach([this](auto& pipeline) { m_impl->Advance(pipeline); });
}

void PipelineLibrary::WaitAll()
{
    // Advance may start a creation again.
    while (m_impl->stats.pendingCount != 0)
    {
        m_impl->ForEach(
            [this](auto& pipeline)
            {
                if (pipeline.job != nullptr && !pipeline.job->isDone)
                {
                    m_impl->workers->Wait(pipeline.job->task);
                }
                m_impl->Advance(pipeline);
            });
    }
}

void PipelineLibrary::Recreate(std::span<const ShaderKey> shaders)
{
    m_impl->ForEach([&](auto& pipeline) { m_impl->Recreate(pipeline, shaders); });
}

PipelineStatus PipelineLibrary::GetStatus(GraphicsPipelineId id) const noexcept
{
    REALITY_ASSERT(ToIndex(id) < m_impl->graphics.size());
    return m_impl->graphics[ToIndex(id)]->status;
}

PipelineStatus PipelineLibrary::GetStatus(ComputePipelineId id) const noexcept
{
    REALITY_ASSERT(ToIndex(id) < m_impl->compute.size());
    return m_impl->compute[ToIndex(id)]->status;
}

nvrhi::IGraphicsPipeline* PipelineLibrary::Get(GraphicsPipelineId id) const noexcept
{
    REALITY_ASSERT(ToIndex(id) < m_impl->graphics.size());
    const Impl::Graphics& pipeline = *m_impl->graphics[ToIndex(id)];
    return pipeline.status == PipelineStatus::Ready ? pipeline.handle.Get() : nullptr;
}

nvrhi::IComputePipeline* PipelineLibrary::Get(ComputePipelineId id) const noexcept
{
    REALITY_ASSERT(ToIndex(id) < m_impl->compute.size());
    const Impl::Compute& pipeline = *m_impl->compute[ToIndex(id)];
    return pipeline.status == PipelineStatus::Ready ? pipeline.handle.Get() : nullptr;
}

nvrhi::IGraphicsPipeline* PipelineLibrary::Get(GraphicsPipelineId id, GraphicsPipelineId fallback) const noexcept
{
    if (nvrhi::IGraphicsPipeline* const pipeline = Get(id))
    {
        return pipeline;
    }
    REALITY_ASSERT(ToIndex(fallback) < m_impl->graphics.size());
    REALITY_ASSERT(CanReplace(m_impl->graphics[ToIndex(fallback)]->request, m_impl->graphics[ToIndex(id)]->request));
    return Get(fallback);
}

PipelineLibraryStats PipelineLibrary::GetStats() const noexcept
{
    return m_impl->stats;
}

} // namespace reality::rendercore
