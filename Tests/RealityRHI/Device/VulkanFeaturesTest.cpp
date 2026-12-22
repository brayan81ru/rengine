#include "Device/VulkanFeatures.h"

#include <doctest/doctest.h>

#include <vector>

using namespace reality::rhi;

namespace
{

std::vector<VkStructureType> Chain(const VkPhysicalDeviceFeatures2& first)
{
    std::vector<VkStructureType> types;
    for (auto node = reinterpret_cast<const VkBaseInStructure*>(&first); node != nullptr; node = node->pNext)
    {
        types.push_back(node->sType);
    }
    return types;
}

} // namespace

TEST_CASE("Only the core structures are chained without extensions")
{
    VulkanFeatures features;
    CHECK(Chain(features.Link({}, false)) ==
          std::vector<VkStructureType>{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2,
                                       VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_1_FEATURES,
                                       VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_2_FEATURES,
                                       VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_3_FEATURES});
}

TEST_CASE("Extension structures follow the set, and linking again drops them")
{
    VulkanFeatures features;
    DeviceFeatureSet all;
    for (std::size_t index = 0; index < kDeviceFeatureCount; ++index)
    {
        all.Add(static_cast<DeviceFeature>(index));
    }
    CHECK(Chain(features.Link(all, false)).size() == 9);
    CHECK(Chain(features.Link(all, true)).size() == 10);

    DeviceFeatureSet mesh;
    mesh.Add(DeviceFeature::MeshShader);
    const auto chain = Chain(features.Link(mesh, false));
    REQUIRE(chain.size() == 5);
    CHECK(chain.back() == VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_MESH_SHADER_FEATURES_EXT);
}

TEST_CASE("A copy can be linked on its own")
{
    VulkanFeatures original;
    original.Link({}, false);
    VulkanFeatures copy = original;
    CHECK(copy.Link({}, false).pNext == &copy.vulkan11);
}

TEST_CASE("The portability structure is chained only when asked for")
{
    VulkanFeatures features;
    const auto chain = Chain(features.Link({}, true));
    REQUIRE(chain.size() == 5);
    CHECK(chain.back() == kPortabilitySubsetFeaturesType);
    CHECK(Chain(features.Link({}, false)).size() == 4);
}
