#pragma once

#include <cstddef>
#include <cstdint>

namespace reality::sandbox
{

// The three times that the benchmark goes the same way under each light.
enum class BenchmarkPass : std::uint8_t
{
    Frame, // As in a game: without measuring the GPU, which takes a good part of the time of the Render Thread.
    Blocks, // Each pass of the render graph measured, and alone in its render pass.
    WithoutLocalShadows, // The same, without the shadows of the point and spot lights.
    Count,
};

constexpr std::size_t kBenchmarkPassCount = static_cast<std::size_t>(BenchmarkPass::Count);

} // namespace reality::sandbox
