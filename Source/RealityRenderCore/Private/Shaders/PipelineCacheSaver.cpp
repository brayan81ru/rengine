#include <RealityRenderCore/Shaders/PipelineCacheSaver.h>

#include <RealityCore/CVar/CVar.h>
#include <RealityCore/Threading/ThreadPool.h>
#include <RealityRHI/Device/PipelineCacheFile.h>
#include <RealityRenderCore/Shaders/PipelineKey.h>
#include <RealityRenderCore/Shaders/PipelineLibrary.h>

#include <chrono>
#include <cstdint>
#include <utility>
#include <vector>

namespace reality::rendercore
{

namespace
{

core::CVar<std::int32_t> CVarSaveInterval("r.PipelineCache.SaveInterval", 30,
                                          "Seconds between two saves of the pipeline cache while running. 0: only when "
                                          "starting and closing.", core::CVarFlags::None, {.m_min = 0, .m_unit = "s"});

} // namespace

struct PipelineCacheSaver::Impl
{
    using Clock = std::chrono::steady_clock;

    // Waits for the save in progress, if any.
    void Finish()
    {
        if (isSaving)
        {
            workers->Wait(task);
            isSaving = false;
        }
    }

    rhi::PipelineCacheFile* file = nullptr;
    const PipelineLibrary* pipelines = nullptr;
    core::ThreadPool* workers = nullptr;
    core::TaskHandle task{};
    bool isSaving = false;
    std::uint32_t savedKeys = 0; // PipelineLibraryStats::newKeyCount of the last save.
    Clock::time_point last = Clock::now();
};

PipelineCacheSaver::PipelineCacheSaver(rhi::PipelineCacheFile& file, const PipelineLibrary& pipelines,
                                       core::ThreadPool& workers)
    : m_impl(std::make_unique<Impl>())
{
    m_impl->file = &file;
    m_impl->pipelines = &pipelines;
    m_impl->workers = &workers;
}

PipelineCacheSaver::~PipelineCacheSaver()
{
    m_impl->Finish();
}

void PipelineCacheSaver::Update()
{
    const std::int32_t interval = CVarSaveInterval.Get();
    if (interval <= 0 || (m_impl->isSaving && !m_impl->workers->IsComplete(m_impl->task)))
    {
        return;
    }
    m_impl->isSaving = false;
    const std::uint32_t newKeys = m_impl->pipelines->GetStats().newKeyCount;
    const Impl::Clock::time_point now = Impl::Clock::now();
    if (newKeys == m_impl->savedKeys || now - m_impl->last < std::chrono::seconds(interval))
    {
        return;
    }
    m_impl->savedKeys = newKeys;
    m_impl->last = now;
    // The keys are copied here, before the data of the driver is read.
    m_impl->task = m_impl->workers->Submit(
        [file = m_impl->file, keys = m_impl->pipelines->GetKeys()]
        { static_cast<void>(file->Save(keys, PipelineKey::kVersion)); },
        core::TaskPriority::Background);
    m_impl->isSaving = true;
}

void PipelineCacheSaver::SaveNow()
{
    m_impl->Finish();
    m_impl->savedKeys = m_impl->pipelines->GetStats().newKeyCount;
    m_impl->last = Impl::Clock::now();
    static_cast<void>(m_impl->file->Save(m_impl->pipelines->GetKeys(), PipelineKey::kVersion));
}

} // namespace reality::rendercore
