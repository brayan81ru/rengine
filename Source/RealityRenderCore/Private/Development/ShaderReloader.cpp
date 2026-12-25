#include <RealityRenderCore/Development/ShaderReloader.h>

#include "Development/HlslFileScanner.h"
#include "RenderCoreLogCategories.h"

#include <RealityCore/CVar/CVar.h>
#include <RealityCore/Log/Log.h>
#include <RealityCore/Material/GeneratedMaterialShader.h>
#include <RealityCore/Platform/Paths.h>
#include <RealityCore/Threading/ThreadPool.h>
#include <RealityRenderCore/Development/HlslShaderSource.h>
#include <RealityRenderCore/Shaders/PipelineLibrary.h>
#include <RealityRenderCore/Shaders/ShaderKey.h>
#include <RealityRenderCore/Shaders/ShaderLibrary.h>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <exception>
#include <optional>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>
#include <vector>

namespace reality::rendercore
{

namespace
{

constexpr std::int32_t kDefaultIntervalMilliseconds = 500;

core::CVar<bool> CVarEnabled("r.Shaders.HotReload.Enabled", true, "Applies the changes of the HLSL files.",
                             core::CVarFlags::DevelopmentOnly);
core::CVar<std::int32_t> CVarInterval("r.Shaders.HotReload.Interval", kDefaultIntervalMilliseconds,
                                      "Milliseconds from one search of changed shaders to the next.",
                                      core::CVarFlags::DevelopmentOnly);

enum class Step : std::uint8_t
{
    Waiting,
    Scanning,
    Reloading
};

} // namespace

struct ShaderReloader::Impl
{
    using Clock = std::chrono::steady_clock;

    struct Reload
    {
        ShaderKey key;
        core::TaskHandle task;
        bool isReloaded = false; // Written by the task.
    };

    Impl(core::ThreadPool& usedWorkers, HlslShaderSource& usedSource, ShaderLibrary& usedShaders,
         PipelineLibrary& usedPipelines)
        : workers(usedWorkers)
        , source(usedSource)
        , shaders(usedShaders)
        , pipelines(usedPipelines)
    {
    }

    void StartScan();
    void StartReloads();
    void Apply();

    core::ThreadPool& workers;
    HlslShaderSource& source;
    ShaderLibrary& shaders;
    PipelineLibrary& pipelines;
    std::optional<HlslFileScanner> scanner; // Nothing if there is no folder.
    Step step = Step::Waiting;
    Clock::time_point nextScan = Clock::now();
    core::TaskHandle scan;
    std::vector<std::string> changed; // Written by the scan.
    std::vector<Reload> reloads;      // Not resized while their tasks run.
    std::atomic<bool> isStopping{false};
};

void ShaderReloader::Impl::StartScan()
{
    changed.clear();
    scan = workers.Submit(
        [this]
        {
            if (isStopping.load(std::memory_order_relaxed))
            {
                return;
            }
            try
            {
                changed = scanner->Scan();
            }
            catch (const std::exception& error)
            {
                REALITY_LOG(LogRenderCore, Error, "The search of changed shaders failed: {}", error.what());
            }
        },
        core::TaskPriority::Background);
    step = Step::Scanning;
}

void ShaderReloader::Impl::StartReloads()
{
    constexpr std::string_view kSource = ".hlsl";
    bool isAllChanged = false;
    std::vector<std::string> paths;
    for (const std::string& file : changed)
    {
        if (file.ends_with(kSource))
        {
            paths.push_back(file.substr(0, file.size() - kSource.size()));
            source.Invalidate(paths.back());
        }
        else
        {
            isAllChanged = true;
        }
    }
    if (isAllChanged)
    {
        source.InvalidateAll();
    }

    // After invalidating: a shader asked for from now on is already compiled from the new source.
    reloads.clear();
    for (ShaderKey& key : shaders.GetKeys())
    {
        if (key.path.starts_with(core::GeneratedMaterialShader::kPathPrefix))
        {
            continue; // Its code comes with its material, which must be cooked again.
        }
        if (isAllChanged || std::find(paths.begin(), paths.end(), key.path) != paths.end())
        {
            reloads.push_back({std::move(key), {}, false});
        }
    }
    if (reloads.empty())
    {
        step = Step::Waiting;
        return;
    }
    REALITY_LOG(LogRenderCore, Info, "Shader files changed, reloading {} shaders", reloads.size());
    for (Reload& reload : reloads)
    {
        reload.task = workers.Submit(
            [this, &reload]
            {
                if (isStopping.load(std::memory_order_relaxed))
                {
                    return;
                }
                try
                {
                    reload.isReloaded = shaders.Reload(reload.key);
                }
                catch (const std::exception& error)
                {
                    REALITY_LOG(LogRenderCore, Error, "A shader could not be reloaded: {}", error.what());
                }
            },
            core::TaskPriority::Background);
    }
    step = Step::Reloading;
}

void ShaderReloader::Impl::Apply()
{
    std::vector<ShaderKey> reloaded;
    for (Reload& reload : reloads)
    {
        if (reload.isReloaded)
        {
            reloaded.push_back(std::move(reload.key));
        }
    }
    reloads.clear();
    pipelines.Recreate(reloaded);
}

ShaderReloader::ShaderReloader(core::ThreadPool& workers, HlslShaderSource& source, ShaderLibrary& shaders,
                               PipelineLibrary& pipelines, std::filesystem::path sourceRoot)
    : m_impl(std::make_unique<Impl>(workers, source, shaders, pipelines))
{
    std::error_code error;
    if (std::filesystem::is_directory(sourceRoot, error))
    {
        m_impl->scanner.emplace(std::move(sourceRoot));
    }
    else
    {
        REALITY_LOG(LogRenderCore, Warning, "Shaders are not reloaded: there is no folder {}",
                    core::Paths::ToUtf8(sourceRoot).value_or("with a name that is not valid Unicode"));
    }
}

ShaderReloader::~ShaderReloader()
{
    m_impl->isStopping.store(true, std::memory_order_relaxed);
    if (m_impl->step == Step::Scanning)
    {
        m_impl->workers.Wait(m_impl->scan);
    }
    for (const Impl::Reload& reload : m_impl->reloads)
    {
        m_impl->workers.Wait(reload.task);
    }
}

void ShaderReloader::Update()
{
    Impl& impl = *m_impl;
    if (!impl.scanner)
    {
        return;
    }
    switch (impl.step)
    {
    case Step::Waiting:
        if (CVarEnabled.Get() && Impl::Clock::now() >= impl.nextScan)
        {
            impl.StartScan();
        }
        break;
    case Step::Scanning:
        if (impl.workers.IsComplete(impl.scan))
        {
            impl.nextScan = Impl::Clock::now() + std::chrono::milliseconds(std::max(CVarInterval.Get(), 1));
            impl.step = Step::Waiting;
            if (!impl.changed.empty())
            {
                impl.StartReloads();
            }
        }
        break;
    case Step::Reloading:
        if (std::all_of(impl.reloads.begin(), impl.reloads.end(),
                        [&](const Impl::Reload& reload) { return impl.workers.IsComplete(reload.task); }))
        {
            impl.Apply();
            impl.step = Step::Waiting;
        }
        break;
    }
}

} // namespace reality::rendercore
