#include "Device/DeviceConfig.h"

#include "Device/GpuProfile.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <cstddef>
#include <cstring>
#include <ostream>
#include <string>
#include <string_view>
#include <vector>

using namespace reality::rhi;

namespace
{

constexpr const char* kPortability = "VK_KHR_portability_subset";

// Turns on every VkBool32 that follows the header of a feature structure.
template <typename T>
void EnableAll(T& structure, std::size_t firstFeature)
{
    auto* bytes = reinterpret_cast<unsigned char*>(&structure);
    for (std::size_t offset = firstFeature; offset + sizeof(VkBool32) <= sizeof(T); offset += sizeof(VkBool32))
    {
        const VkBool32 value = VK_TRUE;
        std::memcpy(bytes + offset, &value, sizeof(value));
    }
}

// A GPU that supports everything.
GpuProfile CompleteGpu()
{
    GpuProfile gpu;
    gpu.info.name = "Test GPU";
    gpu.info.vulkanMajor = 1;
    gpu.info.vulkanMinor = 3;
    gpu.extensions = {
        VK_KHR_SWAPCHAIN_EXTENSION_NAME,
        VK_EXT_DEPTH_CLIP_ENABLE_EXTENSION_NAME,
        VK_EXT_MESH_SHADER_EXTENSION_NAME,
        VK_KHR_ACCELERATION_STRUCTURE_EXTENSION_NAME,
        VK_KHR_DEFERRED_HOST_OPERATIONS_EXTENSION_NAME,
        VK_KHR_RAY_QUERY_EXTENSION_NAME,
        VK_KHR_RAY_TRACING_PIPELINE_EXTENSION_NAME,
    };

    constexpr VkQueueFlags kFlags[] = {VK_QUEUE_GRAPHICS_BIT | VK_QUEUE_COMPUTE_BIT, VK_QUEUE_COMPUTE_BIT,
                                       VK_QUEUE_TRANSFER_BIT};
    for (const VkQueueFlags flags : kFlags)
    {
        QueueFamily family;
        family.properties.queueFlags = flags;
        family.properties.queueCount = 1;
        family.properties.minImageTransferGranularity = {1, 1, 1};
        family.canPresent = true;
        gpu.queueFamilies.push_back(family);
    }

    VulkanFeatures& features = gpu.features;
    EnableAll(features.core.features, 0);
    constexpr std::size_t kHeader = offsetof(VkPhysicalDeviceVulkan12Features, samplerMirrorClampToEdge);
    EnableAll(features.vulkan11, kHeader);
    EnableAll(features.vulkan12, kHeader);
    EnableAll(features.vulkan13, kHeader);
    EnableAll(features.depthClip, kHeader);
    EnableAll(features.meshShader, kHeader);
    EnableAll(features.accelerationStructure, kHeader);
    EnableAll(features.rayQuery, kHeader);
    EnableAll(features.rayTracingPipeline, kHeader);
    return gpu;
}

std::optional<DeviceConfig> Build(const GpuProfile& gpu, DeviceFeatureSet disabled = {},
                                  bool needsPresentation = true)
{
    std::vector<std::string> missing;
    auto config = DeviceConfig::Build(gpu, disabled, needsPresentation, missing);
    CHECK(config.has_value() == missing.empty());
    return config;
}

bool Enables(const DeviceConfig& config, std::string_view extension)
{
    return std::ranges::any_of(config.extensions, [&](const char* name) { return extension == name; });
}

bool Mentions(const std::vector<std::string>& missing, std::string_view text)
{
    return std::ranges::any_of(
        missing, [&](const std::string& lack) { return lack.find(text) != std::string::npos; });
}

using PortabilityFeatures = VkPhysicalDevicePortabilitySubsetFeaturesKHR;

struct PortabilityField
{
    const char* name;
    VkBool32 PortabilityFeatures::* feature;
    bool PortabilityCaps::* capability;
};

#define REALITY_FIELD(field) {#field, &PortabilityFeatures::field, &PortabilityCaps::field}

constexpr PortabilityField kPortabilityFields[] = {
    REALITY_FIELD(constantAlphaColorBlendFactors),
    REALITY_FIELD(events),
    REALITY_FIELD(imageViewFormatReinterpretation),
    REALITY_FIELD(imageViewFormatSwizzle),
    REALITY_FIELD(imageView2DOn3DImage),
    REALITY_FIELD(multisampleArrayImage),
    REALITY_FIELD(mutableComparisonSamplers),
    REALITY_FIELD(pointPolygons),
    REALITY_FIELD(samplerMipLodBias),
    REALITY_FIELD(separateStencilMaskRef),
    REALITY_FIELD(shaderSampleRateInterpolationFunctions),
    REALITY_FIELD(tessellationIsolines),
    REALITY_FIELD(tessellationPointMode),
    REALITY_FIELD(triangleFans),
    REALITY_FIELD(vertexAttributeAccessBeyondStride),
};

#undef REALITY_FIELD

// A GPU with the portability subset that offers all of it.
GpuProfile CompletePortabilityGpu()
{
    GpuProfile gpu = CompleteGpu();
    gpu.extensions.emplace_back(kPortability);
    EnableAll(gpu.features.portability, offsetof(PortabilityFeatures, constantAlphaColorBlendFactors));
    return gpu;
}

bool ChainsPortability(DeviceConfig& config)
{
    const VkPhysicalDeviceFeatures2& first =
        config.features.Link(config.caps.features, config.caps.isPortabilitySubset);
    for (auto node = reinterpret_cast<const VkBaseInStructure*>(&first); node != nullptr; node = node->pNext)
    {
        if (node->sType == kPortabilitySubsetFeaturesType)
        {
            return true;
        }
    }
    return false;
}

} // namespace

TEST_CASE("A complete GPU gets every optional feature")
{
    const auto config = Build(CompleteGpu());
    REQUIRE(config);
    for (std::size_t index = 0; index < kDeviceFeatureCount; ++index)
    {
        const auto feature = static_cast<DeviceFeature>(index);
        CAPTURE(ToString(feature));
        CHECK(config->caps.Has(feature));
    }
    CHECK(config->queues.compute == 1);
    CHECK(config->queues.copy == 2);
    CHECK(Enables(*config, VK_KHR_SWAPCHAIN_EXTENSION_NAME));
    CHECK_FALSE(config->caps.isPortabilitySubset);
    CHECK_FALSE(Enables(*config, kPortability));
}

TEST_CASE("The limits of the GPU reach the capabilities")
{
    GpuProfile gpu = CompleteGpu();
    gpu.maxTextureSize2D = 16384;
    gpu.maxMemoryAllocationSize = 3ull << 30; // Does not fit in 32 bits.
    const auto config = Build(gpu);
    REQUIRE(config);
    CHECK(config->caps.maxTextureSize2D == 16384);
    CHECK(config->caps.maxMemoryAllocationSize == 3ull << 30);
}

TEST_CASE("Only what the engine uses is enabled")
{
    const auto config = Build(CompleteGpu());
    REQUIRE(config);
    CHECK(config->features.vulkan13.dynamicRendering == VK_TRUE);
    CHECK(config->features.core.features.geometryShader == VK_FALSE);
    CHECK(config->features.core.features.robustBufferAccess == VK_FALSE);
    CHECK(config->features.meshShader.multiviewMeshShader == VK_FALSE);
}

TEST_CASE("The memory budget is optional")
{
    GpuProfile gpu = CompleteGpu();
    auto config = Build(gpu);
    REQUIRE(config);
    CHECK_FALSE(config->hasMemoryBudget);
    CHECK_FALSE(Enables(*config, VK_EXT_MEMORY_BUDGET_EXTENSION_NAME));

    gpu.extensions.emplace_back(VK_EXT_MEMORY_BUDGET_EXTENSION_NAME);
    config = Build(gpu);
    REQUIRE(config);
    CHECK(config->hasMemoryBudget);
    CHECK(Enables(*config, VK_EXT_MEMORY_BUDGET_EXTENSION_NAME));
}

TEST_CASE("Old Vulkan and missing requirements are reported")
{
    std::vector<std::string> missing;

    GpuProfile old = CompleteGpu();
    old.info.vulkanMinor = 2;
    CHECK_FALSE(DeviceConfig::Build(old, {}, true, missing));
    REQUIRE(missing.size() == 1);
    CHECK(Mentions(missing, "Vulkan 1.3"));

    GpuProfile lacking = CompleteGpu();
    lacking.features.vulkan13.synchronization2 = VK_FALSE;
    lacking.features.core.features.samplerAnisotropy = VK_FALSE;
    std::erase(lacking.extensions, std::string(VK_KHR_SWAPCHAIN_EXTENSION_NAME));
    lacking.queueFamilies.erase(lacking.queueFamilies.begin());
    CHECK_FALSE(DeviceConfig::Build(lacking, {}, true, missing));
    CHECK(missing.size() == 4);
    CHECK(Mentions(missing, "synchronization2"));
    CHECK(Mentions(missing, "samplerAnisotropy"));
    CHECK(Mentions(missing, VK_KHR_SWAPCHAIN_EXTENSION_NAME));
    CHECK(Mentions(missing, "queue family"));
}

TEST_CASE("Without presentation there is no swapchain")
{
    GpuProfile gpu = CompleteGpu();
    std::erase(gpu.extensions, std::string(VK_KHR_SWAPCHAIN_EXTENSION_NAME));
    for (QueueFamily& family : gpu.queueFamilies)
    {
        family.canPresent = false;
    }
    const auto config = Build(gpu, {}, false);
    REQUIRE(config);
    CHECK_FALSE(Enables(*config, VK_KHR_SWAPCHAIN_EXTENSION_NAME));
}

TEST_CASE("An extension is never enabled without its feature")
{
    GpuProfile gpu = CompleteGpu();
    gpu.features.meshShader.taskShader = VK_FALSE;
    gpu.features.depthClip.depthClipEnable = VK_FALSE;
    gpu.features.rayQuery.rayQuery = VK_FALSE;
    const auto config = Build(gpu);
    REQUIRE(config);
    CHECK_FALSE(config->caps.Has(DeviceFeature::MeshShader));
    CHECK_FALSE(Enables(*config, VK_EXT_MESH_SHADER_EXTENSION_NAME));
    CHECK_FALSE(Enables(*config, VK_EXT_DEPTH_CLIP_ENABLE_EXTENSION_NAME));
    CHECK_FALSE(Enables(*config, VK_KHR_RAY_QUERY_EXTENSION_NAME));
    CHECK(config->features.meshShader.meshShader == VK_FALSE);
    CHECK(config->caps.Has(DeviceFeature::RayTracingPipeline));
}

TEST_CASE("Disabled features are not enabled, nor the ones that imply them")
{
    DeviceFeatureSet disabled;
    disabled.Add(DeviceFeature::AccelerationStructure);
    disabled.Add(DeviceFeature::AsyncComputeQueue);
    disabled.Add(DeviceFeature::CopyQueue);
    disabled.Add(DeviceFeature::DrawIndirectCount);

    const auto config = Build(CompleteGpu(), disabled);
    REQUIRE(config);
    CHECK_FALSE(config->caps.Has(DeviceFeature::AccelerationStructure));
    CHECK_FALSE(config->caps.Has(DeviceFeature::RayQuery));
    CHECK_FALSE(config->caps.Has(DeviceFeature::RayTracingPipeline));
    CHECK_FALSE(Enables(*config, VK_KHR_ACCELERATION_STRUCTURE_EXTENSION_NAME));
    CHECK_FALSE(Enables(*config, VK_KHR_DEFERRED_HOST_OPERATIONS_EXTENSION_NAME));
    CHECK_FALSE(Enables(*config, VK_KHR_RAY_QUERY_EXTENSION_NAME));
    CHECK_FALSE(config->queues.compute);
    CHECK_FALSE(config->queues.copy);
    CHECK(config->features.vulkan12.drawIndirectCount == VK_FALSE);
    CHECK(config->caps.Has(DeviceFeature::MeshShader));
}

TEST_CASE("A complete portability subset is enabled and lacks nothing")
{
    GpuProfile gpu = CompletePortabilityGpu();
    // Must not travel to the structure to enable.
    VkBaseOutStructure other{};
    gpu.features.portability.pNext = &other;

    auto config = Build(gpu);
    REQUIRE(config);
    CHECK(config->caps.isPortabilitySubset);
    CHECK(Enables(*config, kPortability));
    CHECK(config->caps.portability == PortabilityCaps{});
    CHECK(config->features.portability.sType == kPortabilitySubsetFeaturesType);
    CHECK(config->features.portability.pNext == nullptr);
    for (const PortabilityField& field : kPortabilityFields)
    {
        CAPTURE(field.name);
        CHECK(config->features.portability.*field.feature == VK_TRUE);
    }
    CHECK(ChainsPortability(*config));
}

TEST_CASE("What a partial portability subset lacks is reported, and the rest is enabled")
{
    // Like MoltenVK on Apple silicon.
    GpuProfile gpu = CompletePortabilityGpu();
    gpu.features.portability.pointPolygons = VK_FALSE;
    gpu.features.portability.tessellationIsolines = VK_FALSE;
    gpu.features.portability.tessellationPointMode = VK_FALSE;
    gpu.minVertexStrideAlignment = 4;

    const auto config = Build(gpu);
    REQUIRE(config);
    PortabilityCaps expected;
    expected.pointPolygons = false;
    expected.tessellationIsolines = false;
    expected.tessellationPointMode = false;
    expected.minVertexStrideAlignment = 4;
    CHECK(config->caps.portability == expected);
    CHECK(config->features.portability.pointPolygons == VK_FALSE);
    CHECK(config->features.portability.tessellationIsolines == VK_FALSE);
    CHECK(config->features.portability.tessellationPointMode == VK_FALSE);
    CHECK(config->features.portability.mutableComparisonSamplers == VK_TRUE);
    CHECK(config->features.portability.imageViewFormatSwizzle == VK_TRUE);
}

TEST_CASE("Each portability feature is independent of the others")
{
    for (const PortabilityField& missing : kPortabilityFields)
    {
        CAPTURE(missing.name);
        GpuProfile gpu = CompletePortabilityGpu();
        gpu.features.portability.*missing.feature = VK_FALSE;
        const auto config = Build(gpu);
        REQUIRE(config);

        PortabilityCaps expected;
        expected.*missing.capability = false;
        CHECK(config->caps.portability == expected);
        for (const PortabilityField& field : kPortabilityFields)
        {
            CAPTURE(field.name);
            CHECK(config->features.portability.*field.feature ==
                  (field.feature == missing.feature ? VK_FALSE : VK_TRUE));
        }
    }
}

TEST_CASE("Disabled features do not affect the portability subset")
{
    DeviceFeatureSet disabled;
    for (std::size_t index = 0; index < kDeviceFeatureCount; ++index)
    {
        disabled.Add(static_cast<DeviceFeature>(index));
    }
    const auto config = Build(CompletePortabilityGpu(), disabled);
    REQUIRE(config);
    CHECK(config->caps.portability == PortabilityCaps{});
    CHECK(config->features.portability.mutableComparisonSamplers == VK_TRUE);
}

TEST_CASE("Without the extension nothing of the portability subset is enabled or chained")
{
    // Even with data that only the extension would give.
    GpuProfile gpu = CompletePortabilityGpu();
    std::erase(gpu.extensions, std::string(kPortability));
    gpu.features.portability.pointPolygons = VK_FALSE;
    gpu.minVertexStrideAlignment = 4;

    auto config = Build(gpu);
    REQUIRE(config);
    CHECK_FALSE(config->caps.isPortabilitySubset);
    CHECK_FALSE(Enables(*config, kPortability));
    CHECK(config->caps.portability == PortabilityCaps{});
    for (const PortabilityField& field : kPortabilityFields)
    {
        CAPTURE(field.name);
        CHECK(config->features.portability.*field.feature == VK_FALSE);
    }
    CHECK_FALSE(ChainsPortability(*config));
}
