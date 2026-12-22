#include "Device/GpuSelector.h"

#include <RealityRHI/Device/GpuInfo.h>

#include <doctest/doctest.h>

#include <cstdint>
#include <vector>

using namespace reality::rhi;

namespace
{

GpuInfo Gpu(const char* name, GpuType type, std::uint64_t memory)
{
    GpuInfo info;
    info.name = name;
    info.type = type;
    info.deviceLocalMemory = memory;
    return info;
}

} // namespace

TEST_CASE("No GPU, no selection")
{
    CHECK_FALSE(GpuSelector::Select({}, "").has_value());
}

TEST_CASE("The type goes before the memory, then the memory, then the order")
{
    const std::vector<GpuInfo> gpus{
        Gpu("cpu", GpuType::Cpu, 900),           Gpu("other", GpuType::Other, 800),
        Gpu("virtual", GpuType::Virtual, 700),   Gpu("integrated", GpuType::Integrated, 600),
        Gpu("small", GpuType::Discrete, 100),    Gpu("large", GpuType::Discrete, 200),
        Gpu("large again", GpuType::Discrete, 200),
    };
    CHECK(GpuSelector::Select(gpus, "") == 5);
    CHECK(GpuSelector::Select(std::span(gpus).first(4), "") == 3);
    CHECK(GpuSelector::Select(std::span(gpus).first(3), "") == 2);
    CHECK(GpuSelector::Select(std::span(gpus).first(2), "") == 1);
}

TEST_CASE("The preferred name wins, ignoring case, and without a match the best one is used")
{
    const std::vector<GpuInfo> gpus{Gpu("AMD Radeon RX 7900 XTX", GpuType::Discrete, 100),
                                    Gpu("Intel UHD Graphics", GpuType::Integrated, 50)};
    CHECK(GpuSelector::Select(gpus, "uhd") == 1);
    CHECK(GpuSelector::Select(gpus, "RADEON") == 0);
    CHECK(GpuSelector::Select(gpus, "nvidia") == 0);
}
