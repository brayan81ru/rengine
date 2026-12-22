#include "Culling/CullingSettings.h"
#include "Hzb/HzbPass.h"

#include <RealityCore/CVar/CVarRegistry.h>
#include <RealityRenderer/Renderer/GpuCullingStats.h>

#include <doctest/doctest.h>

#include <bit>
#include <cstdint>

using namespace reality;
using renderer::CullingSettings;
using renderer::GpuCullingStats;
using renderer::HzbPass;

TEST_CASE("HZB: half of the depth, rounded up to a power of two, down to one texel")
{
    CHECK(HzbPass::GetExtent({1920, 1080}) == rhi::Extent2D{1024, 1024});
    CHECK(HzbPass::GetMipCount({1920, 1080}) == 11);
    CHECK(HzbPass::GetExtent({2048, 1024}) == rhi::Extent2D{1024, 512});
    CHECK(HzbPass::GetExtent({2049, 1}) == rhi::Extent2D{2048, 1});
    CHECK(HzbPass::GetExtent({1, 1}) == rhi::Extent2D{1, 1});
    CHECK(HzbPass::GetMipCount({1, 1}) == 1);
    for (std::uint32_t size = 1; size < 3000; ++size)
    {
        const rhi::Extent2D extent = HzbPass::GetExtent({size, 1});
        // The last pixel is in the mip 0, and in the only texel of the last mip.
        CHECK(((size - 1) >> 1) < extent.width);
        CHECK(((size - 1) >> HzbPass::GetMipCount({size, 1})) == 0);
        CHECK(std::has_single_bit(extent.width));
    }
}

TEST_CASE("Occlusion: on by default, and never with the culling of the CPU")
{
    core::CVarRegistry& registry = core::CVarRegistry::Get();
    CHECK(CullingSettings::FromCVars().isOcclusionCulling);
    REQUIRE(registry.Set("r.Culling.Occlusion", false, core::CVarLayer::CommandLine) == core::CVarSetResult::Applied);
    CHECK_FALSE(CullingSettings::FromCVars().isOcclusionCulling);
    registry.Clear("r.Culling.Occlusion", core::CVarLayer::CommandLine);
    if (registry.Set("r.Culling.OnCpu", true, core::CVarLayer::CommandLine) == core::CVarSetResult::Applied)
    {
        CHECK_FALSE(CullingSettings::FromCVars().isOcclusionCulling);
        registry.Clear("r.Culling.OnCpu", core::CVarLayer::CommandLine);
    }
}

TEST_CASE("Occlusion: the percentage is of what is in the view")
{
    GpuCullingStats stats;
    CHECK(stats.GetOccludedPercent() == 0.0f);
    stats.instances = 100;
    stats.frustumCulledInstances = 60;
    stats.occludedInstances = 30;
    stats.visibleInstances = 10;
    CHECK(stats.GetOccludedPercent() == 75.0f);
}
