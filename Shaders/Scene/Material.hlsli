#ifndef REALITY_SCENE_MATERIAL_HLSLI
#define REALITY_SCENE_MATERIAL_HLSLI

// ShaderTypes/MaterialData.h, where each field is explained: the build fails if their layouts differ.
struct MaterialData
{
    float4 baseColorFactor;
    float3 emissiveFactor;
    float alphaCutoff;
    float metallicFactor;
    float roughnessFactor;
    float reflectance;
    float normalScale;
    float occlusionStrength;
    uint flags;
    uint baseColorTexture;
    uint metallicRoughnessTexture;
    uint normalTexture;
    uint occlusionTexture;
    uint emissiveTexture;
    uint samplers;
};

// The constants of MaterialData, MaterialTextureSlot and MaterialSamplers.
static const uint MATERIAL_FLAG_MASKED = 1u << 0;
static const uint MATERIAL_FLAG_TWO_SIDED = 1u << 1;

static const uint MATERIAL_SAMPLER_BITS = 5;
static const uint MATERIAL_TEX_COORD_SET_SHIFT = 25;

static const uint MATERIAL_SLOT_BASE_COLOR = 0;
static const uint MATERIAL_SLOT_METALLIC_ROUGHNESS = 1;
static const uint MATERIAL_SLOT_NORMAL = 2;
static const uint MATERIAL_SLOT_OCCLUSION = 3;
static const uint MATERIAL_SLOT_EMISSIVE = 4;

// An index of samplers below MATERIAL_NEAREST_SAMPLER is that of its sampler. The others share that one.
static const uint MATERIAL_ADDRESS_MODE_COUNT = 3;
static const uint MATERIAL_NEAREST_SAMPLER = 9;
static const uint MATERIAL_SAMPLER_COUNT = 10;

// core::MaterialAddressMode.
static const uint MATERIAL_ADDRESS_REPEAT = 0;
static const uint MATERIAL_ADDRESS_MIRRORED_REPEAT = 1;

uint GetMaterialSampler(MaterialData material, uint slot)
{
    return (material.samplers >> (slot * MATERIAL_SAMPLER_BITS)) & ((1u << MATERIAL_SAMPLER_BITS) - 1u);
}

// texCoords: the first set in xy and the second one in zw.
float2 GetMaterialTexCoords(MaterialData material, uint slot, float4 texCoords)
{
    return ((material.samplers >> (MATERIAL_TEX_COORD_SET_SHIFT + slot)) & 1u) != 0 ? texCoords.zw : texCoords.xy;
}

// The coordinate in [0, 1] whose texel, with a nearest filter that clamps, is the one of texCoord with the mode.
float ApplyMaterialAddressMode(float texCoord, uint mode)
{
    if (mode == MATERIAL_ADDRESS_REPEAT)
    {
        return frac(texCoord);
    }
    return mode == MATERIAL_ADDRESS_MIRRORED_REPEAT ? 1.0 - abs(frac(texCoord * 0.5) * 2.0 - 1.0) : texCoord;
}

#endif // REALITY_SCENE_MATERIAL_HLSLI
