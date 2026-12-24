#include "BenchmarkReport.h"

#include "BenchmarkPass.h"
#include "BenchmarkRecorder.h"
#include "GpuBlockClassifier.h"
#include "SampleStatistics.h"

#include <algorithm>
#include <array>
#include <format>
#include <iterator>
#include <string_view>
#include <vector>

namespace reality::sandbox
{

namespace
{

// The table of docs/architecture/performance.md, by GpuBlock. Milliseconds.
struct BlockBudget
{
    std::string_view name;
    double milliseconds;
};

constexpr std::array<BlockBudget, kGpuBlockCount - 1> kGpuBudgets{{
    {"Culling, geometría y G-buffer", 1.8},
    {"Sombras del Sol", 1.2},
    {"Sombras de luces locales", 0.8},
    {"Iluminación", 1.2},
    {"GI, oclusión ambiental y reflejos", 1.5},
    {"Cielo, niebla, transparencias y partículas", 0.8},
    {"TAA y post-procesado", 0.8},
}};
constexpr double kGpuBudget = 8.1;
constexpr double kFrameTarget = 8.3; // 120 frames per second.
constexpr double kFrameLimit = 10.0; // 100.
constexpr double kGameThreadBudget = 8.0;
constexpr double kRenderThreadBudget = 4.0;

constexpr std::size_t ToIndex(GpuBlock block) noexcept
{
    return static_cast<std::size_t>(block);
}

constexpr std::size_t GetPassIndex(std::size_t scenario, BenchmarkPass pass) noexcept
{
    return scenario * kBenchmarkPassCount + static_cast<std::size_t>(pass);
}

// The frames of a scenario that have everything, one series for each number.
struct Series
{
    std::array<std::vector<float>, kGpuBlockCount> blocks; // LocalShadows has their maps and what it costs to read them.
    std::vector<float> shadowMask;
    std::vector<float> localRead;
    std::vector<float> gpu; // Without Other.
    std::vector<float> frame;
    std::vector<float> gameThread;
    std::vector<float> renderThread;
};

Series MakeSeries(const BenchmarkRecorder& recorder, std::size_t scenario)
{
    Series series;
    for (const FrameSample& sample : recorder.GetPass(GetPassIndex(scenario, BenchmarkPass::Frame)))
    {
        series.frame.push_back(sample.frame);
        series.gameThread.push_back(sample.gameThread);
        series.renderThread.push_back(sample.renderThread);
    }
    const std::span<const FrameSample> complete = recorder.GetPass(GetPassIndex(scenario, BenchmarkPass::Blocks));
    const std::span<const FrameSample> without =
        recorder.GetPass(GetPassIndex(scenario, BenchmarkPass::WithoutLocalShadows));
    for (std::size_t i = 0; i < complete.size(); ++i)
    {
        const FrameSample& sample = complete[i];
        if (!sample.hasGpu || !without[i].hasGpu)
        {
            continue;
        }
        std::array<float, kGpuBlockCount> blocks = sample.blocks;
        float& lighting = blocks[ToIndex(GpuBlock::Lighting)];
        const float read = std::max(lighting - without[i].blocks[ToIndex(GpuBlock::Lighting)], 0.0f);
        lighting -= read;
        blocks[ToIndex(GpuBlock::LocalShadows)] += read;
        float total = 0.0f;
        for (std::size_t block = 0; block < kGpuBlockCount; ++block)
        {
            series.blocks[block].push_back(blocks[block]);
            total += block != ToIndex(GpuBlock::Other) ? blocks[block] : 0.0f;
        }
        series.gpu.push_back(total);
        series.localRead.push_back(read);
        series.shadowMask.push_back(sample.shadowMask);
    }
    return series;
}

void AddRow(std::string& text, std::string_view name, double budget, const std::vector<float>& samples)
{
    const SampleStatistics statistics = SampleStatistics::FromSamples(samples);
    const std::string_view verdict = statistics.percentile99 <= budget ? "Sí"
        : statistics.mean <= budget                                    ? "Solo la media"
                                                                       : "**No**";
    std::format_to(std::back_inserter(text), "| {} | {:.1f} | {:.2f} | {:.2f} | {} |\n", name, budget, statistics.mean,
                   statistics.percentile99, verdict);
}

// Without a budget of its own.
void AddDetail(std::string& text, std::string_view name, const std::vector<float>& samples)
{
    const SampleStatistics statistics = SampleStatistics::FromSamples(samples);
    std::format_to(std::back_inserter(text), "| {} | | {:.2f} | {:.2f} | |\n", name, statistics.mean,
                   statistics.percentile99);
}

// The passes that cost the most, and those that GpuBlockClassifier does not know.
void AddPasses(std::string& text, const BenchmarkRecorder& recorder, std::size_t pass)
{
    constexpr double kLeast = 0.02; // Milliseconds of those that are listed.
    const std::span<const FrameSample> samples = recorder.GetPass(pass);
    const auto count = static_cast<double>(std::max<std::ptrdiff_t>(std::ranges::count(samples, true, &FrameSample::hasGpu), 1));
    text += "\nPasadas del grafo de más de 0,02 ms de media, con las sombras de las luces locales:\n\n"
            "| Bloque | Pasada | Media |\n|---|---|---|\n";
    for (const auto& [key, milliseconds] : recorder.GetPassTimes(pass))
    {
        const auto& [block, name] = key;
        const bool isKnown = GpuBlockClassifier::IsKnown(name);
        if (milliseconds / count >= kLeast || !isKnown)
        {
            const std::string_view blockName = !isKnown ? "**Desconocida**"
                : block == GpuBlock::Other              ? "Fuera del presupuesto"
                                                        : kGpuBudgets[ToIndex(block)].name;
            std::format_to(std::back_inserter(text), "| {} | {} | {:.3f} |\n", blockName, name, milliseconds / count);
        }
    }
}

} // namespace

std::string BenchmarkReport::MakeText(const Machine& machine, std::span<const BenchmarkScenario> scenarios,
                                      const BenchmarkRecorder& recorder)
{
    std::string text = std::format("# Medición del escenario de referencia\n\n"
                                   "- GPU: {} ({})\n- Compilación: {}\n- Perfil: {}\n- Imagen: {}x{}\n"
                                   "- Tiempos en ms. Presupuestos de `docs/architecture/performance.md`\n"
                                   "- El frame y los hilos, sin medir la GPU, como en un juego; los bloques, en otra pasada\n",
                                   machine.gpu, machine.driver, machine.build, machine.profile, machine.extent.width,
                                   machine.extent.height);
    for (std::size_t scenario = 0; scenario < scenarios.size(); ++scenario)
    {
        const Series series = MakeSeries(recorder, scenario);
        const double fps = 1000.0 / std::max(SampleStatistics::FromSamples(series.frame).mean, 1.0e-3);
        std::format_to(std::back_inserter(text),
                       "\n## {}\n\n{} frames, {} con tiempos de GPU. Media: {:.0f} fps.\n\n"
                       "| Bloque | Presupuesto | Media | Percentil 99 | Cumple |\n|---|---|---|---|---|\n",
                       scenarios[scenario].title, series.frame.size(), series.gpu.size(), fps);
        AddRow(text, "Frame, objetivo de 120 fps", kFrameTarget, series.frame);
        AddRow(text, "Frame, techo de 100 fps", kFrameLimit, series.frame);
        AddRow(text, "GPU, total", kGpuBudget, series.gpu);
        for (std::size_t block = 0; block < kGpuBudgets.size(); ++block)
        {
            AddRow(text, kGpuBudgets[block].name, kGpuBudgets[block].milliseconds, series.blocks[block]);
        }
        AddRow(text, "Game Thread", kGameThreadBudget, series.gameThread);
        AddRow(text, "Render Thread", kRenderThreadBudget, series.renderThread);
        AddDetail(text, "Del Sol: máscara", series.shadowMask);
        AddDetail(text, "De las luces locales: lectura", series.localRead);
        AddDetail(text, "GPU, fuera del presupuesto", series.blocks[ToIndex(GpuBlock::Other)]);
        AddPasses(text, recorder, GetPassIndex(scenario, BenchmarkPass::Blocks));
    }
    return text;
}

std::string BenchmarkReport::MakeTable(std::span<const BenchmarkScenario> scenarios, const BenchmarkRecorder& recorder)
{
    std::string text = "scenario,pass,index,frame,gameThread,renderThread,hasGpu,geometry,sunShadows,"
                       "localShadowMaps,lighting,indirectLighting,skyAndTranslucents,postProcess,other,shadowMask\n";
    for (std::size_t pass = 0; pass < scenarios.size() * kBenchmarkPassCount; ++pass)
    {
        std::size_t index = 0;
        for (const FrameSample& sample : recorder.GetPass(pass))
        {
            std::format_to(std::back_inserter(text), "{},{},{},{:.4f},{:.4f},{:.4f},{}", pass / kBenchmarkPassCount,
                           pass % kBenchmarkPassCount, index++, sample.frame, sample.gameThread,
                           sample.renderThread, sample.hasGpu ? 1 : 0);
            for (const float block : sample.blocks)
            {
                std::format_to(std::back_inserter(text), ",{:.4f}", block);
            }
            std::format_to(std::back_inserter(text), ",{:.4f}\n", sample.shadowMask);
        }
    }
    return text;
}

} // namespace reality::sandbox
