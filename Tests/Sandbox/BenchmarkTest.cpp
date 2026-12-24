// What turns the times of the frames into the report of docs/architecture/performance.md, without a GPU.
#include "Benchmark/BenchmarkPass.h"
#include "Benchmark/BenchmarkRecorder.h"
#include "Benchmark/BenchmarkReport.h"
#include "Benchmark/GpuBlockClassifier.h"
#include "Benchmark/SampleStatistics.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

using namespace reality;
using sandbox::BenchmarkPass;
using sandbox::BenchmarkRecorder;
using sandbox::GpuBlock;
using sandbox::GpuBlockClassifier;
using sandbox::SampleStatistics;

namespace
{

constexpr std::size_t kFrames = 4;

// The passes of a frame, one millisecond each, but for the lighting.
std::vector<rendercore::RdgGroupTiming> MakeTimings(float lighting)
{
    return {{"InstanceCulling", 1, 1.0f}, {"GBuffer.Clusters", 1, 1.0f}, {"ShadowDepth", 1, 1.0f},
            {"ShadowMask", 1, 1.0f},      {"ShadowDepth", 1, 1.0f},      {"Lighting", 1, lighting}};
}

} // namespace

TEST_CASE("Benchmark: the mean and the percentile 99")
{
    CHECK(SampleStatistics::FromSamples({}).mean == 0.0);
    std::vector<float> samples;
    for (int i = 200; i > 0; --i)
    {
        samples.push_back(static_cast<float>(i));
    }
    const SampleStatistics statistics = SampleStatistics::FromSamples(samples);
    CHECK(statistics.mean == doctest::Approx(100.5));
    CHECK(statistics.percentile99 == doctest::Approx(198.0));
}

TEST_CASE("Benchmark: a pass that several blocks have is of the one where it is")
{
    GpuBlockClassifier classifier;
    CHECK(classifier.Classify("InstanceCulling.Headers") == GpuBlock::Geometry);
    CHECK(classifier.Classify("GBuffer") == GpuBlock::Geometry);
    CHECK(classifier.Classify("GBuffer.Clusters") == GpuBlock::Geometry);
    CHECK(classifier.Classify("ShadowDepth.Clusters") == GpuBlock::SunShadows);
    CHECK(classifier.Classify("ShadowMask") == GpuBlock::SunShadows);
    CHECK(classifier.Classify("ShadowDepth.Clusters") == GpuBlock::LocalShadows);
    CHECK(classifier.Classify("Lighting") == GpuBlock::Lighting);
    CHECK(classifier.Classify("Translucents") == GpuBlock::SkyAndTranslucents);
    CHECK(classifier.Classify("Tonemap") == GpuBlock::PostProcess);
    CHECK(classifier.Classify("SomethingNew") == GpuBlock::Other);
    CHECK(classifier.Classify("BuildTlas") == GpuBlock::Other);
    CHECK(GpuBlockClassifier::IsKnown("BuildTlas"));
    CHECK(GpuBlockClassifier::IsKnown("ShadowDepth.Clusters"));
    CHECK_FALSE(GpuBlockClassifier::IsKnown("SomethingNew"));
}

TEST_CASE("Benchmark: the times of the GPU go to their own frame, and the shadows of the lights are what the lighting saves")
{
    BenchmarkRecorder recorder(sandbox::kBenchmarkPassCount, kFrames);
    std::uint64_t graph = 0;
    const auto draw = [&](BenchmarkPass pass, std::size_t index, bool isMeasured) {
        const sandbox::BenchmarkFrame frame{static_cast<std::size_t>(pass), index, isMeasured};
        recorder.AddGameThread(frame, 2.0f);
        recorder.AddFrame(frame, ++graph, 3.0f);
        if (pass != BenchmarkPass::Frame && isMeasured)
        {
            recorder.AddGpu(graph, MakeTimings(pass == BenchmarkPass::Blocks ? 5.0f : 2.0f));
        }
    };
    for (const BenchmarkPass pass : {BenchmarkPass::Frame, BenchmarkPass::Blocks, BenchmarkPass::WithoutLocalShadows})
    {
        draw(pass, 0, false);
        for (std::size_t i = 0; i < kFrames; ++i)
        {
            draw(pass, i, true);
        }
    }
    recorder.AddGpu(graph + 7, MakeTimings(100.0f)); // Of nobody.

    const auto blocks = recorder.GetPass(static_cast<std::size_t>(BenchmarkPass::Blocks));
    REQUIRE(blocks.size() == kFrames);
    CHECK(blocks[3].hasGpu);
    CHECK(blocks[3].blocks[static_cast<std::size_t>(GpuBlock::Geometry)] == doctest::Approx(2.0));
    CHECK(blocks[3].blocks[static_cast<std::size_t>(GpuBlock::SunShadows)] == doctest::Approx(2.0));
    CHECK(blocks[3].shadowMask == doctest::Approx(1.0));
    CHECK_FALSE(recorder.GetPass(static_cast<std::size_t>(BenchmarkPass::Frame))[0].hasGpu);

    const std::array<sandbox::BenchmarkScenario, 1> scenarios{{{"Test"}}};
    const std::string text = sandbox::BenchmarkReport::MakeText({}, scenarios, recorder);
    CHECK(text.find("| Sombras de luces locales | 0.8 | 4.00 | 4.00 | **No** |") != std::string::npos);
    CHECK(text.find("| Iluminación | 1.2 | 2.00 | 2.00 | **No** |") != std::string::npos);
    CHECK(text.find("| Render Thread | 4.0 | 3.00 | 3.00 | Sí |") != std::string::npos);
    CHECK(text.find("Desconocida") == std::string::npos);

    // The names of the columns, and each frame of each pass.
    const std::string table = sandbox::BenchmarkReport::MakeTable(scenarios, recorder);
    CHECK(static_cast<std::size_t>(std::count(table.begin(), table.end(), '\n'))
          == 1 + sandbox::kBenchmarkPassCount * kFrames);
}
