// The translucent surfaces, drawn and lit at once: renderer::ForwardPass.
#include "Scene/Draw.hlsli"
#include "Scene/MeshSurface.hlsli"
#include "Scene/MeshVertex.hlsli"

#define LIGHTING_SET SCENE_PASS_SET
#define LIGHTING_BINDING 16
#include "Lighting/SurfaceLighting.hlsli"

[[vk::push_constant]] VisibleDraw g_Draw;

MeshVaryings mainVS(uint vertex : SV_VertexID)
{
    return LoadMeshVertex(g_Draw.instance, g_Draw.lod, g_Draw.material, vertex);
}

// Premultiplied. As in glTF, alpha is coverage: it also multiplies the reflections and the emission.
// Source: Porter and Duff, "Compositing Digital Images", SIGGRAPH 1984.
float4 mainPS(MeshVaryings input, bool isFrontFace : SV_IsFrontFace) : SV_Target0
{
    const MaterialData material = g_Materials[input.material];
    const float4 baseColor = GetBaseColor(material, input);
    const Surface surface = GetSurface(material, input, baseColor.rgb, isFrontFace);
    const float3 emission = min(GetEmission(material, input), GBUFFER_MAX_LUMINANCE);
    const float alpha = saturate(baseColor.a);
    return float4((emission + ShadeSurface(g_View, surface, input.position.xyz)) * alpha, alpha);
}
