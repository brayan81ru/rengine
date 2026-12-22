#include "Device/GpuSelector.h"

#include "Device/AsciiText.h"

#include <RealityRHI/Device/GpuInfo.h>

namespace reality::rhi
{

namespace
{

int RankOf(GpuType type) noexcept
{
    switch (type)
    {
    case GpuType::Discrete:
        return 4;
    case GpuType::Integrated:
        return 3;
    case GpuType::Virtual:
        return 2;
    case GpuType::Other:
        return 1;
    case GpuType::Cpu:
        break;
    }
    return 0;
}

bool IsBetter(const GpuInfo& a, const GpuInfo& b) noexcept
{
    if (RankOf(a.type) != RankOf(b.type))
    {
        return RankOf(a.type) > RankOf(b.type);
    }
    return a.deviceLocalMemory > b.deviceLocalMemory;
}

} // namespace

std::optional<std::size_t> GpuSelector::Select(std::span<const GpuInfo> gpus,
                                               std::string_view preferredName) noexcept
{
    std::optional<std::size_t> best;
    std::optional<std::size_t> preferred;
    for (std::size_t index = 0; index < gpus.size(); ++index)
    {
        const GpuInfo& gpu = gpus[index];
        if (!best || IsBetter(gpu, gpus[*best]))
        {
            best = index;
        }
        if (!preferredName.empty() && AsciiText::ContainsIgnoreCase(gpu.name, preferredName) &&
            (!preferred || IsBetter(gpu, gpus[*preferred])))
        {
            preferred = index;
        }
    }
    return preferred ? preferred : best;
}

} // namespace reality::rhi
