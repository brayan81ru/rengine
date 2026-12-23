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
    header.reserved = words.w;
    return header;
}

// The only way in which a material reads a texture. texCoords: the first set in xy and the second one in zw, as in
// MaterialInput; which one is used is of each material.
float4 SampleMaterialTexture(MaterialTexture materialTexture, float4 texCoords)
{
    const uint reference = materialTexture.reference;
    const uint texture = reference & ((1u << MATERIAL_TEXTURE_INDEX_BITS) - 1u);
    if (texture == BINDLESS_INVALID_INDEX)
    {
        return materialTexture.defaultValue;
    }
    const uint index = (reference >> MATERIAL_TEXTURE_INDEX_BITS) & ((1u << MATERIAL_TEXTURE_SAMPLER_BITS) - 1u);
    const float2 uv = (reference >> MATERIAL_TEXTURE_TEX_COORD_SET_SHIFT) != 0 ? texCoords.zw : texCoords.xy;
    if (index < MATERIAL_NEAREST_SAMPLER)
    {
        return BINDLESS_TEXTURE_2D(texture).Sample(g_MaterialSamplers[NonUniformResourceIndex(index)], uv);
    }
    // See renderer::MaterialSamplers. The gradients of the original coordinates, because the others jump at the edges.
    const uint modes = index - MATERIAL_NEAREST_SAMPLER;
    const float2 address = float2(ApplyMaterialAddressMode(uv.x, modes % MATERIAL_ADDRESS_MODE_COUNT),
                                  ApplyMaterialAddressMode(uv.y, modes / MATERIAL_ADDRESS_MODE_COUNT));
    return BINDLESS_TEXTURE_2D(texture).SampleGrad(g_MaterialSamplers[MATERIAL_NEAREST_SAMPLER], address, ddx(uv),
                                                   ddy(uv));
}

#endif // REALITY_SCENE_SCENE_BINDINGS_HLSLI
