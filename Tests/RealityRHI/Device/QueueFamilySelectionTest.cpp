#include "Device/QueueFamilySelection.h"

#include "Device/QueueFamily.h"

#include <doctest/doctest.h>

#include <cstdint>
#include <vector>

using namespace reality::rhi;

namespace
{

constexpr VkQueueFlags kGraphics = VK_QUEUE_GRAPHICS_BIT | VK_QUEUE_COMPUTE_BIT | VK_QUEUE_TRANSFER_BIT;
constexpr VkQueueFlags kCompute = VK_QUEUE_COMPUTE_BIT | VK_QUEUE_TRANSFER_BIT;

QueueFamily Family(VkQueueFlags flags, bool canPresent = false, std::uint32_t count = 1,
                   VkExtent3D granularity = {1, 1, 1})
{
    QueueFamily family;
    family.properties.queueFlags = flags;
    family.properties.queueCount = count;
    family.properties.minImageTransferGranularity = granularity;
    family.canPresent = canPresent;
    return family;
}

} // namespace

TEST_CASE("Dedicated compute and copy families")
{
    const std::vector<QueueFamily> families{Family(kGraphics, true), Family(kCompute),
                                            Family(VK_QUEUE_TRANSFER_BIT)};
    const auto selection = QueueFamilySelection::Select(families, true);
    REQUIRE(selection);
    CHECK(selection->graphics == 0);
    CHECK(selection->compute == 1);
    CHECK(selection->copy == 2);
}

TEST_CASE("Graphics must present only if presentation is needed")
{
    const std::vector<QueueFamily> families{Family(kGraphics), Family(kGraphics, true)};
    CHECK(QueueFamilySelection::Select(families, true)->graphics == 1);
    CHECK(QueueFamilySelection::Select(families, false)->graphics == 0);
    CHECK_FALSE(QueueFamilySelection::Select(std::span(families).first(1), true));
}

TEST_CASE("Unsuitable families are not used")
{
    const std::vector<QueueFamily> families{
        Family(kGraphics, false, 0),
        Family(VK_QUEUE_GRAPHICS_BIT),
        Family(VK_QUEUE_TRANSFER_BIT, false, 1, {16, 16, 8}),
        Family(VK_QUEUE_TRANSFER_BIT | VK_QUEUE_VIDEO_DECODE_BIT_KHR),
        Family(kCompute, false, 0),
    };
    CHECK_FALSE(QueueFamilySelection::Select(families, false));

    std::vector<QueueFamily> withGraphics = families;
    withGraphics.push_back(Family(kGraphics));
    const auto selection = QueueFamilySelection::Select(withGraphics, false);
    REQUIRE(selection);
    CHECK(selection->graphics == 5);
    CHECK_FALSE(selection->compute);
    CHECK_FALSE(selection->copy);
}
