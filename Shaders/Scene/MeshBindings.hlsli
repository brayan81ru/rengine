// The bindings of every shader that draws meshes: renderer::MeshBindings.
#ifndef REALITY_SCENE_MESH_BINDINGS_HLSLI
#define REALITY_SCENE_MESH_BINDINGS_HLSLI

#include "Bindless/Bindless.hlsli"
#include "Scene/Draw.hlsli"
#include "Scene/Instance.hlsli"
#include "Scene/Material.hlsli"
#include "Scene/View.hlsli"

[[vk::binding(0, BINDLESS_FIRST_REGULAR_SET)]] ConstantBuffer<ViewConstants> g_View;
[[vk::binding(1, BINDLESS_FIRST_REGULAR_SET)]] StructuredBuffer<InstanceData> g_Instances;
[[vk::binding(2, BINDLESS_FIRST_REGULAR_SET)]] StructuredBuffer<MaterialData> g_Materials;
[[vk::binding(3, BINDLESS_FIRST_REGULAR_SET)]] SamplerState g_MaterialSamplers[MATERIAL_SAMPLER_COUNT];
[[vk::push_constant]] DrawConstants g_Draw;

// The instance and the material are the same for the whole draw, and so is everything read from them: the arrays do
// not need NonUniformResourceIndex, and texture reads inside of an if that depends on them have valid derivatives.

// fallback, if the material does not have the texture.
float4 SampleMaterial(MaterialData material, uint slot, uint texture, float4 texCoords, float4 fallback)
{
    if (texture == BINDLESS_INVALID_INDEX)
    {
        return fallback;
    }
    return g_BindlessTextures2D[texture].Sample(g_MaterialSamplers[GetMaterialSampler(material, slot)],
                                                GetMaterialTexCoords(material, slot, texCoords));
}

#endif // REALITY_SCENE_MESH_BINDINGS_HLSLI
