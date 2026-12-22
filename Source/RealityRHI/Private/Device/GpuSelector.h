#pragma once

#include <cstddef>
#include <optional>
#include <span>
#include <string_view>

namespace reality::rhi
{

struct GpuInfo;

// Which of the compatible GPUs to use. Pure function.
struct GpuSelector
{
    // Index of the best GPU whose name contains preferredName, ignoring ASCII case. If it is empty or
    // none matches, the best of all. Nothing if gpus is empty.
    //
    // Best: by type, in the order Discrete, Integrated, Virtual, Other, Cpu; then the one with more
    // device local memory; then the first one.
    static std::optional<std::size_t> Select(std::span<const GpuInfo> gpus,
                                             std::string_view preferredName) noexcept;
};

} // namespace reality::rhi
