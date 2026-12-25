// The bindings of every shader that culls or draws meshes: renderer::SceneBindings. What only one pass needs goes in
// the next set, from the binding 16 on.
#ifndef REALITY_SCENE_SCENE_BINDINGS_HLSLI
#define REALITY_SCENE_SCENE_BINDINGS_HLSLI

#include "Bindless/Bindless.hlsli"
#include "Meshlets/Cluster.hlsli"
#include "Scene/Instance.hlsli"
#include "Scene/Material.hlsli"
#include "Scene/MeshTables.hlsli"
#include "Scene/View.hlsli"

#define SCENE_SET BINDLESS_FIRST_REGULAR_SET
#define SCENE_PASS_SET 3

[[vk::binding(0, SCENE_SET)]] ConstantBuffer<ViewConstants> g_View;
[[vk::binding(1, SCENE_SET)]] StructuredBuffer<GpuInstanceData> g_Instances;
[[vk::binding(2, SCENE_SET)]] StructuredBuffer<float4> g_Translations; // Of the instances, relative to the camera.
[[vk::binding(3, SCENE_SET)]] StructuredBuffer<InstanceDrawData> g_InstanceDraws;
[[vk::binding(4, SCENE_SET)]] StructuredBuffer<uint> g_CommandIndices; // By batch.
[[vk::binding(5, SCENE_SET)]] StructuredBuffer<GpuMeshData> g_Meshes;
[[vk::binding(6, SCENE_SET)]] StructuredBuffer<GpuLodData> g_Lods;
[[vk::binding(7, SCENE_SET)]] StructuredBuffer<GpuCluster> g_Clusters;
[[vk::binding(8, SCENE_SET)]] StructuredBuffer<GpuClusterGroup> g_ClusterGroups;
[[vk::binding(9, SCENE_SET)]] StructuredBuffer<GpuClusterNode> g_ClusterNodes;
[[vk::binding(10, SCENE_SET)]] ByteAddressBuffer g_Materials; // Blocks, see MaterialBlockHeader.
[[vk::binding(11, SCENE_SET)]] SamplerState g_MaterialSamplers[MATERIAL_SAMPLER_COUNT];
[[vk::binding(12, SCENE_SET)]] StructuredBuffer<GpuPreviousTransform> g_PreviousTransforms; // By instance.

// One draw has instances with different materials, so everything that comes from them needs NonUniformResourceIndex.
// Within a triangle, and so within a quad of pixels, the material is the same: texture reads inside of an if that
// depends on it have valid derivatives.

// block: the address of the material in g_Materials, in bytes.
MaterialBlockHeader LoadMaterialHeader(uint block)
{
    const uint4 words = g_Materials.Load4(block);
    MaterialBlockHeader header;
    header.flags = words.x;
    header.alphaCutoff = asfloat(words.y);
    header.shadingModel = words.z;
    header.rayColor = words.w;
    return header;
}

// The fields of a MaterialTextureReference.
uint GetMaterialTextureIndex(uint reference)
{
    return reference & ((1u << MATERIAL_TEXTURE_INDEX_BITS) - 1u);
}

uint GetMaterialSamplerIndex(uint reference)
{
    return (reference >> MATERIAL_TEXTURE_INDEX_BITS) & ((1u << MATERIAL_TEXTURE_SAMPLER_BITS) - 1u);
}

bool IsMaterialTexCoordSet1(uint reference)
{
    return (reference >> MATERIAL_TEXTURE_TEX_COORD_SET_SHIFT) != 0;
}

// For MATERIAL_NEAREST_SAMPLER: see renderer::MaterialSamplers. samplerIndex: the one of the reference.
float2 ApplyMaterialAddressModes(float2 uv, uint samplerIndex)
{
    const uint modes = samplerIndex - MATERIAL_NEAREST_SAMPLER;
    return float2(ApplyMaterialAddressMode(uv.x, modes % MATERIAL_ADDRESS_MODE_COUNT),
                  ApplyMaterialAddressMode(uv.y, modes / MATERIAL_ADDRESS_MODE_COUNT));
}

// The only way in which a material reads a texture. texCoords: the first set in xy and the second one in zw, as in
// MaterialInput; which one is used is of each material.
float4 SampleMaterialTexture(MaterialTexture materialTexture, float4 texCoords)
{
    const uint reference = materialTexture.reference;
    const uint texture = GetMaterialTextureIndex(reference);
    if (texture == BINDLESS_INVALID_INDEX)
    {
        return materialTexture.defaultValue;
    }
    const uint index = GetMaterialSamplerIndex(reference);
    const float2 uv = IsMaterialTexCoordSet1(reference) ? texCoords.zw : texCoords.xy;
    if (index < MATERIAL_NEAREST_SAMPLER)
    {
        return BINDLESS_TEXTURE_2D(texture).Sample(g_MaterialSamplers[NonUniformResourceIndex(index)], uv);
    }
    // The gradients of the original coordinates, because the others jump at the edges.
    return BINDLESS_TEXTURE_2D(texture).SampleGrad(g_MaterialSamplers[MATERIAL_NEAREST_SAMPLER],
                                                   ApplyMaterialAddressModes(uv, index), ddx(uv), ddy(uv));
}

// The same without derivatives, for the hits of the rays. widths: what the sample covers of the first set of coordinates
// and of the second one, in their units. 0 is the largest mip. There is no anisotropic filter.
float4 SampleMaterialTextureLevel(MaterialTexture materialTexture, float4 texCoords, float2 widths)
{
    const uint reference = materialTexture.reference;
    const uint texture = GetMaterialTextureIndex(reference);
    if (texture == BINDLESS_INVALID_INDEX)
    {
        return materialTexture.defaultValue;
    }
    const uint index = GetMaterialSamplerIndex(reference);
    const bool isSet1 = IsMaterialTexCoordSet1(reference);
    const float2 uv = isSet1 ? texCoords.zw : texCoords.xy;
    float2 size;
    BINDLESS_TEXTURE_2D(texture).GetDimensions(size.x, size.y);
    // log2 of the texels that it covers. The minimum is only so that it is not -infinity.
    const float level = log2(max((isSet1 ? widths.y : widths.x) * sqrt(size.x * size.y), 1e-6));
    if (index < MATERIAL_NEAREST_SAMPLER)
    {
        return BINDLESS_TEXTURE_2D(texture).SampleLevel(g_MaterialSamplers[NonUniformResourceIndex(index)], uv, level);
    }
    return BINDLESS_TEXTURE_2D(texture).SampleLevel(g_MaterialSamplers[MATERIAL_NEAREST_SAMPLER],
                                                    ApplyMaterialAddressModes(uv, index), level);
}

#endif // REALITY_SCENE_SCENE_BINDINGS_HLSLI
