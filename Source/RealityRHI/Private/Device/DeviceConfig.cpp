#include "Device/DeviceConfig.h"

#include "Device/GpuProfile.h"

#include <format>

namespace reality::rhi
{

namespace
{

void Require(VkBool32 supported, VkBool32& enabled, const char* name, std::vector<std::string>& missing)
{
    if (supported != VK_TRUE)
    {
        missing.push_back(std::format("feature {}", name));
        return;
    }
    enabled = VK_TRUE;
}

#define REALITY_REQUIRE(structure, feature) \
    Require(supported.structure.feature, enabled.structure.feature, #feature, missing)

// Everything here is mandatory in Vulkan 1.3 or present on every desktop GPU of the last decade and
// on MoltenVK with Apple silicon.
void RequireFeatures(const VulkanFeatures& supported, VulkanFeatures& enabled,
                     std::vector<std::string>& missing)
{
    // NVRHI creates anisotropic samplers, per target blending, wireframe and depth bias clamp
    // pipelines, and cube array views without asking.
    REALITY_REQUIRE(core.features, samplerAnisotropy);
    REALITY_REQUIRE(core.features, independentBlend);
    REALITY_REQUIRE(core.features, fillModeNonSolid);
    REALITY_REQUIRE(core.features, depthBiasClamp);
    REALITY_REQUIRE(core.features, imageCubeArray);
    // Cooked textures are BC compressed.
    REALITY_REQUIRE(core.features, textureCompressionBC);
    // GPU driven drawing: many draws per call, each with its own instance data.
    REALITY_REQUIRE(core.features, multiDrawIndirect);
    REALITY_REQUIRE(core.features, drawIndirectFirstInstance);
    // Order independent effects write from pixel shaders.
    REALITY_REQUIRE(core.features, fragmentStoresAndAtomics);
    // DXC declares typed UAVs without a format.
    REALITY_REQUIRE(core.features, shaderStorageImageReadWithoutFormat);
    REALITY_REQUIRE(core.features, shaderStorageImageWriteWithoutFormat);
    // Bindless tables.
    REALITY_REQUIRE(core.features, shaderSampledImageArrayDynamicIndexing);
    REALITY_REQUIRE(core.features, shaderStorageBufferArrayDynamicIndexing);

    // SV_InstanceID and SV_VertexID with a base instance or vertex.
    REALITY_REQUIRE(vulkan11, shaderDrawParameters);

    // NVRHI tracks every queue with a timeline semaphore.
    REALITY_REQUIRE(vulkan12, timelineSemaphore);
    // Acceleration structures and the shaders that address buffers directly.
    REALITY_REQUIRE(vulkan12, bufferDeviceAddress);
    // Bindless tables, with the flags that the binding layouts of NVRHI set.
    REALITY_REQUIRE(vulkan12, runtimeDescriptorArray);
    REALITY_REQUIRE(vulkan12, descriptorBindingPartiallyBound);
    REALITY_REQUIRE(vulkan12, descriptorBindingUpdateUnusedWhilePending);
    REALITY_REQUIRE(vulkan12, descriptorBindingSampledImageUpdateAfterBind);
    REALITY_REQUIRE(vulkan12, descriptorBindingStorageImageUpdateAfterBind);
    REALITY_REQUIRE(vulkan12, descriptorBindingStorageBufferUpdateAfterBind);
    REALITY_REQUIRE(vulkan12, descriptorBindingUniformTexelBufferUpdateAfterBind);
    REALITY_REQUIRE(vulkan12, descriptorBindingStorageTexelBufferUpdateAfterBind);
    REALITY_REQUIRE(vulkan12, shaderSampledImageArrayNonUniformIndexing);
    REALITY_REQUIRE(vulkan12, shaderStorageBufferArrayNonUniformIndexing);
    REALITY_REQUIRE(vulkan12, shaderStorageImageArrayNonUniformIndexing);

    // NVRHI records barriers and render passes with these.
    REALITY_REQUIRE(vulkan13, synchronization2);
    REALITY_REQUIRE(vulkan13, dynamicRendering);
    // What DXC emits for discard when it targets Vulkan 1.3.
    REALITY_REQUIRE(vulkan13, shaderDemoteToHelperInvocation);
}

#undef REALITY_REQUIRE

// Enables everything the portability subset offers and notes what it does not. Field by field: the
// structure of supported also has a pNext.
void EnablePortability(const GpuProfile& gpu, VulkanFeatures& enabled, PortabilityCaps& caps)
{
    const auto enable = [&](VkBool32 VkPhysicalDevicePortabilitySubsetFeaturesKHR::* feature,
                            bool PortabilityCaps::* capability)
    {
        const bool isSupported = gpu.features.portability.*feature == VK_TRUE;
        enabled.portability.*feature = isSupported ? VK_TRUE : VK_FALSE;
        caps.*capability = isSupported;
    };

#define REALITY_PORTABILITY(feature) \
    enable(&VkPhysicalDevicePortabilitySubsetFeaturesKHR::feature, &PortabilityCaps::feature)

    REALITY_PORTABILITY(constantAlphaColorBlendFactors);
    REALITY_PORTABILITY(events);
    REALITY_PORTABILITY(imageViewFormatReinterpretation);
    REALITY_PORTABILITY(imageViewFormatSwizzle);
    REALITY_PORTABILITY(imageView2DOn3DImage);
    REALITY_PORTABILITY(multisampleArrayImage);
    REALITY_PORTABILITY(mutableComparisonSamplers);
    REALITY_PORTABILITY(pointPolygons);
    REALITY_PORTABILITY(samplerMipLodBias);
    REALITY_PORTABILITY(separateStencilMaskRef);
    REALITY_PORTABILITY(shaderSampleRateInterpolationFunctions);
    REALITY_PORTABILITY(tessellationIsolines);
    REALITY_PORTABILITY(tessellationPointMode);
    REALITY_PORTABILITY(triangleFans);
    REALITY_PORTABILITY(vertexAttributeAccessBeyondStride);

#undef REALITY_PORTABILITY

    caps.minVertexStrideAlignment = gpu.minVertexStrideAlignment;
}

} // namespace

std::optional<DeviceConfig> DeviceConfig::Build(const GpuProfile& gpu, DeviceFeatureSet disabled,
                                                bool needsPresentation, std::vector<std::string>& missing)
{
    missing.clear();
    // Without 1.3 the features were not even queried: there is nothing else to say.
    if (gpu.info.vulkanMajor < 1 || (gpu.info.vulkanMajor == 1 && gpu.info.vulkanMinor < 3))
    {
        missing.push_back(std::format("Vulkan 1.3 (it has {}.{})", gpu.info.vulkanMajor,
                                      gpu.info.vulkanMinor));
        return std::nullopt;
    }

    DeviceConfig config;
    const VulkanFeatures& supported = gpu.features;
    VulkanFeatures& enabled = config.features;
    RequireFeatures(supported, enabled, missing);

    const std::optional<QueueFamilySelection> selection =
        QueueFamilySelection::Select(gpu.queueFamilies, needsPresentation);
    if (!selection)
    {
        missing.emplace_back(needsPresentation
                                 ? "a queue family with graphics, compute and presentation"
                                 : "a queue family with graphics and compute");
    }

    if (needsPresentation)
    {
        if (gpu.HasExtension(VK_KHR_SWAPCHAIN_EXTENSION_NAME))
        {
            config.extensions.push_back(VK_KHR_SWAPCHAIN_EXTENSION_NAME);
        }
        else
        {
            missing.push_back(std::format("extension {}", VK_KHR_SWAPCHAIN_EXTENSION_NAME));
        }
    }

    if (!missing.empty())
    {
        return std::nullopt;
    }
    config.queues = *selection;

    const bool isPortability = gpu.HasExtension(VK_KHR_PORTABILITY_SUBSET_EXTENSION_NAME);
    if (isPortability)
    {
        config.extensions.push_back(VK_KHR_PORTABILITY_SUBSET_EXTENSION_NAME);
        EnablePortability(gpu, enabled, config.caps.portability);
    }

    DeviceFeatureSet& offered = config.caps.features;
    // Adds the feature if nothing prevents it.
    const auto offer = [&](DeviceFeature feature, bool isSupported)
    {
        if (isSupported && !disabled.Has(feature))
        {
            offered.Add(feature);
            return true;
        }
        return false;
    };

    if (!offer(DeviceFeature::AsyncComputeQueue, config.queues.compute.has_value()))
    {
        config.queues.compute.reset();
    }
    if (!offer(DeviceFeature::CopyQueue, config.queues.copy.has_value()))
    {
        config.queues.copy.reset();
    }
    if (offer(DeviceFeature::DrawIndirectCount, supported.vulkan12.drawIndirectCount == VK_TRUE))
    {
        enabled.vulkan12.drawIndirectCount = VK_TRUE;
    }
    if (offer(DeviceFeature::SamplerMinMax, supported.vulkan12.samplerFilterMinmax == VK_TRUE))
    {
        enabled.vulkan12.samplerFilterMinmax = VK_TRUE;
    }
    if (offer(DeviceFeature::DepthClipDisable,
              gpu.HasExtension(VK_EXT_DEPTH_CLIP_ENABLE_EXTENSION_NAME) &&
                  supported.depthClip.depthClipEnable == VK_TRUE))
    {
        config.extensions.push_back(VK_EXT_DEPTH_CLIP_ENABLE_EXTENSION_NAME);
        enabled.depthClip.depthClipEnable = VK_TRUE;
    }
    if (offer(DeviceFeature::MeshShader, gpu.HasExtension(VK_EXT_MESH_SHADER_EXTENSION_NAME) &&
                                             supported.meshShader.meshShader == VK_TRUE &&
                                             supported.meshShader.taskShader == VK_TRUE))
    {
        config.extensions.push_back(VK_EXT_MESH_SHADER_EXTENSION_NAME);
        enabled.meshShader.meshShader = VK_TRUE;
        enabled.meshShader.taskShader = VK_TRUE;
    }
    if (offer(DeviceFeature::AccelerationStructure,
              gpu.HasExtension(VK_KHR_ACCELERATION_STRUCTURE_EXTENSION_NAME) &&
                  gpu.HasExtension(VK_KHR_DEFERRED_HOST_OPERATIONS_EXTENSION_NAME) &&
                  supported.accelerationStructure.accelerationStructure == VK_TRUE))
    {
        config.extensions.push_back(VK_KHR_ACCELERATION_STRUCTURE_EXTENSION_NAME);
        config.extensions.push_back(VK_KHR_DEFERRED_HOST_OPERATIONS_EXTENSION_NAME);
        enabled.accelerationStructure.accelerationStructure = VK_TRUE;
    }

    const bool hasAccelerationStructure = offered.Has(DeviceFeature::AccelerationStructure);
    if (offer(DeviceFeature::RayQuery, hasAccelerationStructure &&
                                           gpu.HasExtension(VK_KHR_RAY_QUERY_EXTENSION_NAME) &&
                                           supported.rayQuery.rayQuery == VK_TRUE))
    {
        config.extensions.push_back(VK_KHR_RAY_QUERY_EXTENSION_NAME);
        enabled.rayQuery.rayQuery = VK_TRUE;
    }
    if (offer(DeviceFeature::RayTracingPipeline,
              hasAccelerationStructure &&
                  gpu.HasExtension(VK_KHR_RAY_TRACING_PIPELINE_EXTENSION_NAME) &&
                  supported.rayTracingPipeline.rayTracingPipeline == VK_TRUE))
    {
        config.extensions.push_back(VK_KHR_RAY_TRACING_PIPELINE_EXTENSION_NAME);
        enabled.rayTracingPipeline.rayTracingPipeline = VK_TRUE;
    }

    // Not a DeviceFeature: only Device::QueryMemory cares.
    if (gpu.HasExtension(VK_EXT_MEMORY_BUDGET_EXTENSION_NAME))
    {
        config.extensions.push_back(VK_EXT_MEMORY_BUDGET_EXTENSION_NAME);
        config.hasMemoryBudget = true;
    }

    // Not a DeviceFeature: only NVRHI cares, to build bindless layouts.
    enabled.vulkan12.descriptorBindingUniformBufferUpdateAfterBind =
        supported.vulkan12.descriptorBindingUniformBufferUpdateAfterBind;

    config.caps.gpu = gpu.info;
    config.caps.maxTextureSize2D = gpu.maxTextureSize2D;
    config.caps.maxSamplerAnisotropy = gpu.maxSamplerAnisotropy;
    config.caps.maxMemoryAllocationSize = gpu.maxMemoryAllocationSize;
    config.caps.maxBindlessTextures = gpu.maxBindlessTextures;
    config.caps.maxBindlessBuffers = gpu.maxBindlessBuffers;
    config.caps.isPortabilitySubset = isPortability;
    return config;
}

} // namespace reality::rhi
