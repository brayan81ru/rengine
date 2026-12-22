#include "Swapchain/SurfaceFormat.h"

#include <doctest/doctest.h>

#include <array>

using reality::rhi::SurfaceFormat;

namespace
{

constexpr VkColorSpaceKHR kSrgb = VK_COLOR_SPACE_SRGB_NONLINEAR_KHR;

} // namespace

TEST_CASE("BGRA is preferred over RGBA, whatever the order")
{
    const std::array<VkSurfaceFormatKHR, 3> available{{{VK_FORMAT_R8G8B8A8_SRGB, kSrgb},
                                                       {VK_FORMAT_B8G8R8A8_UNORM, kSrgb},
                                                       {VK_FORMAT_B8G8R8A8_SRGB, kSrgb}}};
    const auto selected = SurfaceFormat::Select(available);
    REQUIRE(selected);
    CHECK(selected->format == nvrhi::Format::SBGRA8_UNORM);
    CHECK(selected->vulkan.format == VK_FORMAT_B8G8R8A8_SRGB);
}

TEST_CASE("RGBA if there is no BGRA")
{
    const std::array<VkSurfaceFormatKHR, 1> available{{{VK_FORMAT_R8G8B8A8_SRGB, kSrgb}}};
    const auto selected = SurfaceFormat::Select(available);
    REQUIRE(selected);
    CHECK(selected->format == nvrhi::Format::SRGBA8_UNORM);
}

TEST_CASE("Nothing without an sRGB format in the sRGB color space")
{
    const std::array<VkSurfaceFormatKHR, 2> available{
        {{VK_FORMAT_B8G8R8A8_UNORM, kSrgb},
         {VK_FORMAT_B8G8R8A8_SRGB, VK_COLOR_SPACE_HDR10_ST2084_EXT}}};
    CHECK_FALSE(SurfaceFormat::Select(available));
    CHECK_FALSE(SurfaceFormat::Select({}));
}
