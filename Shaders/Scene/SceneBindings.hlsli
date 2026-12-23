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
[[vk::binding(10, SCENE_SET)]] StructuredBuffer<MaterialData> g_Materials;
[[vk::binding(11, SCENE_SET)]] SamplerState g_MaterialSamplers[MATERIAL_SAMPLER_COUNT];

// One draw has instances with different materials, so everything that comes from them needs NonUniformResourceIndex.
// Within a triangle, and so within a quad of pixels, the material is the same: texture reads inside of an if that
// depends on it have valid derivatives.

// fallback, if the material does not have the texture.
float4 SampleMaterial(MaterialData material, uint slot, uint texture, float4 texCoords, float4 fallback)
{
    if (texture == BINDLESS_INVALID_INDEX)
    {
        return fallback;
    }
    const uint index = GetMaterialSampler(material, slot);
    const float2 uv = GetMaterialTexCoords(material, slot, texCoords);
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
