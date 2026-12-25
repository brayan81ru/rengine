#ifndef REALITY_SCENE_MATERIAL_HLSLI
#define REALITY_SCENE_MATERIAL_HLSLI

// The start of the block of every material: ShaderTypes/MaterialBlockHeader.h, where each field is explained. It is read
// from a raw buffer, so the build cannot compare the layouts: MaterialShadersGpuTest does it.
struct MaterialBlockHeader
{
    uint flags;
    float alphaCutoff;
    uint shadingModel;
    uint rayColor;
};

// The constants of MaterialBlockHeader, core::MaterialLayout, MaterialTextureReference and MaterialSamplers.
static const uint MATERIAL_FLAG_MASKED = 1u << 0;
static const uint MATERIAL_FLAG_TWO_SIDED = 1u << 1;
static const uint MATERIAL_FLAG_DITHERED = 1u << 2;

static const uint MATERIAL_BLOCK_ALIGNMENT = 16;

static const uint MATERIAL_TEXTURE_INDEX_BITS = 26;
static const uint MATERIAL_TEXTURE_SAMPLER_BITS = 5;
static const uint MATERIAL_TEXTURE_TEX_COORD_SET_SHIFT = 31;

// A sampler index below MATERIAL_NEAREST_SAMPLER is that of its sampler. The others share that one.
static const uint MATERIAL_ADDRESS_MODE_COUNT = 3;
static const uint MATERIAL_NEAREST_SAMPLER = 9;
static const uint MATERIAL_SAMPLER_COUNT = 10;

// core::MaterialAddressMode.
static const uint MATERIAL_ADDRESS_REPEAT = 0;
static const uint MATERIAL_ADDRESS_MIRRORED_REPEAT = 1;

// A texture of a material, for SampleMaterialTexture.
struct MaterialTexture
{
    uint reference; // MaterialTextureReference.
    float4 defaultValue; // What it gives if the material does not have it.
};

MaterialTexture MakeMaterialTexture(uint reference, float4 defaultValue)
{
    MaterialTexture materialTexture;
    materialTexture.reference = reference;
    materialTexture.defaultValue = defaultValue;
    return materialTexture;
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
