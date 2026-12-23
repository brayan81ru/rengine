// The vertices of the translucent surfaces: renderer::ForwardPass. The pixel shader is forwardPS of each material, see
// Material/SurfacePasses.hlsli.
#include "Scene/Draw.hlsli"
#include "Scene/MeshVertex.hlsli"

[[vk::push_constant]] VisibleDraw g_Draw;

MeshVaryings mainVS(uint vertex : SV_VertexID)
{
    return LoadMeshVertex(g_Draw.instance, g_Draw.lod, g_Draw.material, vertex);
}
