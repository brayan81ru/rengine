#pragma once

#include "ShaderTypes/ShadowCascadeData.h"

#include <RealityCore/Math/Glm.h>

#include <cstdint>

namespace reality::renderer
{

// The shadows of the Sun, and the filter and the bias of those of every light, in the GPU: ShadowConstants of Shaders/Shadows/ShadowConstants.hlsli, a constant buffer. See
// ViewConstants, ShadowFilterSettings and ShadowBiasSettings. How they are used is in docs/architecture/shadows.md.
struct ShadowConstants
{
    static constexpr std::uint32_t kMaxCascades = 4; // CascadeSettings::kMaxCount.
    static constexpr std::uint32_t kMaxSearchSamples = 32; // ShadowFilterSettings::kMaxSearchSamples.
    static constexpr std::uint32_t kMaxLocalSearchSamples = 48; // LocalShadowSettings::kMaxSearchSamples.
    static constexpr std::uint32_t kMaxFilterSamples = 64; // ShadowFilterSettings::kMaxFilterSamples.

    // LightBasis.
    glm::vec3 right{1.0f, 0.0f, 0.0f};
    float tanAngularRadius = 0.0f; // Of DirectionalLightProxy::angularRadius, half of the disc of the light.
    glm::vec3 up{0.0f, 0.0f, -1.0f};
    float resolution = 1.0f; // Texels of the side of a map.
    glm::vec3 toLight{0.0f, 1.0f, 0.0f};
    std::uint32_t cascadeCount = 0; // 0: there are none of the Sun.

    ShadowCascadeData cascades[kMaxCascades];

    // Hard: one sample and both radii 0. Pcf: both radii are r.Shadows.PCF.Radius. So only Pcss is another branch.
    std::uint32_t filter = 0; // ShadowFilter.
    std::uint32_t searchSampleCount = 0;
    std::uint32_t filterSampleCount = 1; // The most, with Pcss.
    std::uint32_t isUsingFarLayer = 0;

    float transition = 0.15f; // CascadeSettings::transition.
    float minRadius = 0.0f; // Texels.
    float maxRadius = 0.0f;
    float grazingCosine = 0.05f;

    float depthBias = 0.0f; // Texels, see ShadowBiasSettings.
    float slopeBias = 0.0f;
    float normalBias = 0.0f;
    float maxSlope = 20.0f;

    // Meters for each meter to the camera: how far the surface that is seen may be from the real one, by its level of
    // detail. The one of the maps is another, and would shade it. On the screen it is r.Mesh.MaxErrorPixels.
    float receiverError = 0.0f;
    float samplesPerTexel = 0.0f; // ShadowFilterSettings::samplesPerTexel. Only Pcss.
    // Of the point and spot lights: LocalShadowSettings.
    std::uint32_t localFilterSampleCount = 1; // At most filterSampleCount.
    float localFaceBlend = 0.0f; // Texels.
    std::uint32_t localSearchSampleCount = 0;
    float localMinContribution = 0.0f; // LocalShadowSettings::minContribution.
    std::uint32_t reserved1 = 0;
    std::uint32_t reserved2 = 0;

    glm::vec4 searchSamples[kMaxSearchSamples] = {}; // ShadowSampleDisk::MakeSearch.
    glm::vec4 localSearchSamples[kMaxLocalSearchSamples] = {}; // The same, for the point and spot lights.
    glm::vec4 filterSamples[kMaxFilterSamples] = {}; // ShadowSampleDisk::MakeSpiral.
};

static_assert(sizeof(ShadowConstants) == 2560);

} // namespace reality::renderer
