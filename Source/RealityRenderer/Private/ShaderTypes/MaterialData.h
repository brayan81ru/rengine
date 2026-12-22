#pragma once

#include <RealityCore/Math/Glm.h>

#include <cstdint>

namespace reality::renderer
{

// A material of Core_PBR: MaterialData of Shaders/Scene/Material.hlsli, an element of a structured buffer. See
// ViewConstants. The defaults are those of core::CorePbrMaterial, where each parameter is explained.
struct MaterialData
{
    static constexpr std::uint32_t kFlagMasked = 1u << 0; // Discards where alpha < alphaCutoff.
    static constexpr std::uint32_t kFlagTwoSided = 1u << 1; // The normal is flipped in back faces.

    // See samplers. The first bits have, for each MaterialTextureSlot, an index of MaterialSamplers.
    static constexpr std::uint32_t kSamplerBits = 5;
    // From this one on, one bit for each slot: it uses the second set of texture coordinates.
    static constexpr std::uint32_t kTexCoordSetShift = 25;

    glm::vec4 baseColorFactor{1.0f};
    glm::vec3 emissiveFactor{0.0f}; // cd/m2, without the exposure.
    float alphaCutoff = 0.5f;

    float metallicFactor = 1.0f;
    float roughnessFactor = 1.0f;
    // As in Filament, f0 of dielectrics = 0.16 * reflectance^2: 0.5 is the 4 % of glTF. No file has it yet.
    float reflectance = 0.5f;
    float normalScale = 1.0f;

    float occlusionStrength = 1.0f;
    std::uint32_t flags = 0;
    // rhi::BindlessTextureIndex. 0: there is no texture, only its factor.
    std::uint32_t baseColorTexture = 0;
    std::uint32_t metallicRoughnessTexture = 0;

    std::uint32_t normalTexture = 0;
    std::uint32_t occlusionTexture = 0;
    std::uint32_t emissiveTexture = 0;
    std::uint32_t samplers = 0;
};

static_assert(sizeof(MaterialData) == 80);

} // namespace reality::renderer
