#include "BenchmarkRun.h"

#include "../SandboxLog.h"
#include "BenchmarkPass.h"
#include "BenchmarkRecorder.h"
#include "BenchmarkReport.h"

#include <RealityCore/CVar/CVar.h>
#include <RealityCore/CVar/CVarRegistry.h>
#include <RealityCore/CVar/CVarText.h>
#include <RealityCore/CVar/ICVar.h>
#include <RealityCore/Log/Log.h>
#include <RealityCore/Platform/FileSystem.h>
#include <RealityCore/Platform/Paths.h>
#include <RealityRHI/Device/DeviceCaps.h>
#include <RealityRenderer/Renderer/SceneRendererStats.h>

#include <algorithm>
#include <filesystem>
#include <iterator>
#include <optional>
#include <string>
#include <string_view>

namespace reality::sandbox
{

namespace
{

core::CVar<bool> CVarBenchmark("sys.Sandbox.Benchmark", false,
                               "Measures the reference scene, writes the report and quits.", core::CVarFlags::StartupOnly);
core::CVar<std::int32_t> CVarWidth("sys.Sandbox.Benchmark.Width", 3840, "Width of the image that is measured.",
                                   core::CVarFlags::StartupOnly);
core::CVar<std::int32_t> CVarHeight("sys.Sandbox.Benchmark.Height", 2160, "Height of the image that is measured.",
                                    core::CVarFlags::StartupOnly);
core::CVar<std::int32_t> CVarFrames("sys.Sandbox.Benchmark.Frames", 2880, "Frames that are measured in each pass.",
                                    core::CVarFlags::StartupOnly);
core::CVar<std::int32_t> CVarWarmUpFrames("sys.Sandbox.Benchmark.WarmUpFrames", 240,
                                          "Frames before each pass that are not measured.", core::CVarFlags::StartupOnly);
core::CVar<float> CVarFrameRate("sys.Sandbox.Benchmark.FrameRate", 120.0f,
                                "Frames for each second of the game of the benchmark.", core::CVarFlags::StartupOnly);
core::CVar<std::string> CVarOutput("sys.Sandbox.Benchmark.Output", "Benchmark", "Folder of the report.",
                                   core::CVarFlags::StartupOnly);

constexpr std::int32_t kMaxSide = 16384;
constexpr std::int32_t kMaxFrames = 100000;

// A clear afternoon; the light that costs the most, nearly parallel to the ground, with its shadows everywhere; and the night,
// where the lamps are all the light.
constexpr BenchmarkScenario kScenarios[] = {
    {"Tarde, Sol a 30°", 30.0f, 60000.0f, 6000.0f, 11.0f},
    {"Sol rasante, a 5°", 5.0f, 9000.0f, 1200.0f, 4.0f},
    {"Noche, con luna", 30.0f, 0.0f, 0.0f, 0.0f, true},
};
constexpr std::size_t kPassCount = std::size(kScenarios) * kBenchmarkPassCount;

std::string GetText(const core::CVarRegistry& registry, std::string_view name)
{
    const core::ICVar* const cvar = registry.Find(name);
    return cvar != nullptr ? core::CVarText::Format(cvar->GetValue()) : std::string("?");
}

void Set(core::CVarRegistry& registry, std::string_view name, const core::CVarValue& value)
{
    registry.Set(name, value, core::CVarLayer::Runtime);
}

} // namespace

bool BenchmarkRun::IsRequested()
{
    return CVarBenchmark.Get();
}

BenchmarkRun::BenchmarkRun(core::CVarRegistry& registry)
    : m_registry(registry)
    , m_extent{static_cast<std::uint32_t>(std::clamp(CVarWidth.Get(), 1, kMaxSide)),
               static_cast<std::uint32_t>(std::clamp(CVarHeight.Get(), 1, kMaxSide))}
    , m_frameCount(static_cast<std::size_t>(std::clamp(CVarFrames.Get(), 1, kMaxFrames)))
    , m_warmUpFrames(static_cast<std::size_t>(std::clamp(CVarWarmUpFrames.Get(), 0, kMaxFrames)))
    , m_step(1.0 / static_cast<double>(std::max(CVarFrameRate.Get(), 1.0f)))
    , m_recorder(std::make_unique<BenchmarkRecorder>(kPassCount, m_frameCount))
{
    Set(m_registry, "r.Swapchain.VSync", std::int32_t{0});
    Set(m_registry, "sys.Stats.Visible", false);
    SetPass(0);
}

BenchmarkRun::~BenchmarkRun() = default;

void BenchmarkRun::SetPass(std::size_t pass)
{
    m_frame = {pass, 0, false};
    m_waited = 0;
    const BenchmarkScenario& scenario = kScenarios[pass / kBenchmarkPassCount];
    Set(m_registry, "sys.Sandbox.Night", scenario.isNight);
    Set(m_registry, "sys.Sandbox.Sun.Elevation", scenario.sunElevation);
    Set(m_registry, "sys.Sandbox.Sun.Illuminance", scenario.sunIlluminance);
    Set(m_registry, "sys.Sandbox.Sky.Intensity", scenario.skyIntensity);
    Set(m_registry, "sys.Sandbox.Camera.Aperture", scenario.aperture);
    const auto kind = static_cast<BenchmarkPass>(pass % kBenchmarkPassCount);
    Set(m_registry, "r.RDG.GpuTimings", kind != BenchmarkPass::Frame);
    Set(m_registry, "r.RDG.MergePasses", kind == BenchmarkPass::Frame); // See GpuBlockClassifier.
    Set(m_registry, "r.Shadows.Local.Enabled", kind != BenchmarkPass::WithoutLocalShadows);
    REALITY_LOG(LogSandbox, Info, "Benchmark: pass {} of {}", pass + 1, kPassCount);
}

bool BenchmarkRun::Advance(const renderer::SceneRendererStats& stats)
{
    if (!m_frame.isMeasured)
    {
        // The warm up starts again while something is still loading.
        const std::uint32_t loaded = stats.loadedMeshes + stats.loadedMaterials + stats.loadedTextures;
        m_waited = loaded != m_loadedAssets || loaded == 0 ? 0 : m_waited + 1;
        m_loadedAssets = loaded;
        m_frame.isMeasured = m_waited > m_warmUpFrames;
        return true;
    }
    if (++m_frame.index < m_frameCount)
    {
        return true;
    }
    if (m_frame.pass + 1 == kPassCount)
    {
        m_isFinished = true;
        return false;
    }
    SetPass(m_frame.pass + 1);
    return true;
}

double BenchmarkRun::GetProgress() const noexcept
{
    return static_cast<double>(m_frame.index) / static_cast<double>(m_frameCount);
}

double BenchmarkRun::GetTime() const noexcept
{
    return static_cast<double>(m_frame.index) * m_step;
}

bool BenchmarkRun::WriteReport(const rhi::DeviceCaps& caps) const
{
    if (!m_isFinished)
    {
        REALITY_LOG(LogSandbox, Error, "The benchmark was interrupted: there is no report");
        return false;
    }
    BenchmarkReport::Machine machine;
    machine.gpu = caps.gpu.name;
    machine.driver = caps.gpu.driverName + " " + caps.gpu.driverInfo;
#if REALITY_SHIPPING
    machine.build = "Shipping";
#else
    machine.build = "de desarrollo, no Shipping: **los tiempos no valen**";
#endif
    machine.profile = GetText(m_registry, "sys.Scalability.Profile");
    machine.extent = m_extent;
    const std::string text = BenchmarkReport::MakeText(machine, kScenarios, *m_recorder);
    const std::string table = BenchmarkReport::MakeTable(kScenarios, *m_recorder);

    const std::optional<std::filesystem::path> folder = core::Paths::FromUtf8(CVarOutput.Get());
    if (!folder || !core::FileSystem::CreateDirectories(*folder)
        || !core::FileSystem::WriteText(*folder / "Benchmark.md", text)
        || !core::FileSystem::WriteText(*folder / "Benchmark.csv", table))
    {
        REALITY_LOG(LogSandbox, Error, "Cannot write the report of the benchmark to {}", CVarOutput.Get());
        return false;
    }
    REALITY_LOG(LogSandbox, Info, "Benchmark written to {}:\n{}", CVarOutput.Get(), text);
    return true;
}

} // namespace reality::sandbox
