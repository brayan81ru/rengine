#pragma once

#include <cstdint>

namespace reality::rhi
{

// The parts of Vulkan that every full implementation has, but one with VK_KHR_portability_subset
// (DeviceCaps::isPortabilitySubset) may lack. Field names follow
// VkPhysicalDevicePortabilitySubsetFeaturesKHR.
//
// The default value lacks nothing, and is what a device without the extension has: whoever uses one
// of these checks its field and never needs to check isPortabilitySubset.
//
// Unlike DeviceFeature, these are not optional abilities: r.Device.DisabledFeatures does not affect
// them, and lacking one never rejects a GPU. Using one that is false is invalid even if it seems to
// work, and the validation layers may not report it.
struct PortabilityCaps
{
    // Constant alpha as a blend factor of the color. NVRHI only has nvrhi::BlendFactor::ConstantColor,
    // which does the same with the alpha in every channel.
    bool constantAlphaColorBlendFactors = true;
    // VkEvent. NVRHI does not use it: its event queries are timeline semaphores.
    bool events = true;
    // Texture views whose format has other components, or other bits in each one, than the texture.
    // Fallback: convert in the shader.
    bool imageViewFormatReinterpretation = true;
    // Texture views with a component mapping other than identity. Fallback: swizzle in the shader.
    bool imageViewFormatSwizzle = true;
    // 2D and 2D array views of a 3D texture. Fallback: a 3D view in a compute shader.
    bool imageView2DOn3DImage = true;
    // 2D array textures with several samples per texel. Fallback: one texture per layer.
    bool multisampleArrayImage = true;
    // Comparison samplers in descriptors, the only ones NVRHI makes. Fallback: compare in the shader.
    bool mutableComparisonSamplers = true;
    // Polygons drawn as points. NVRHI has no such fill mode.
    bool pointPolygons = true;
    // nvrhi::SamplerDesc::mipBias other than zero. Fallback: SampleBias or SampleGrad in the shader.
    bool samplerMipLodBias = true;
    // Different stencil references for front and back faces. NVRHI always sets the same one.
    bool separateStencilMaskRef = true;
    // Triangle fan topology. Fallback: triangle list.
    bool triangleFans = true;
    // Vertex attributes that end beyond the stride of their binding. Fallback: a larger stride.
    bool vertexAttributeAccessBeyondStride = true;

    // These three depend on core features that the engine does not enable (sampleRateShading and
    // tessellationShader), so true only means that the subset is not what prevents their use.
    bool shaderSampleRateInterpolationFunctions = true;
    bool tessellationIsolines = true;
    bool tessellationPointMode = true;

    // Bytes, a power of two. The stride of every vertex buffer binding must be a multiple of it; if
    // it is not 1, a stride of zero is not valid either.
    std::uint32_t minVertexStrideAlignment = 1;

    // Comparing with PortabilityCaps{} tells whether the device lacks anything.
    bool operator==(const PortabilityCaps&) const noexcept = default;
};

} // namespace reality::rhi
