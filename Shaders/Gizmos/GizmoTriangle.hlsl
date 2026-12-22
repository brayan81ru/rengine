// The triangles of renderer::GizmoPass: of a flat color and visible from both sides.
#include "Gizmos/Gizmo.hlsli"

// ShaderTypes/GizmoTriangleData.h, where each field is explained: the build fails if their layouts differ.
struct GizmoTriangleData
{
    float3 a;
    uint depthMode;
    float3 b;
    uint reserved0;
    float3 c;
    uint reserved1;
    float4 color;
};
[[vk::binding(1, 0)]] StructuredBuffer<GizmoTriangleData> g_Triangles;

struct Varyings
{
    float4 position : SV_Position;
    nointerpolation float4 color : COLOR0;
    nointerpolation uint depthMode : DEPTHMODE;
};

Varyings mainVS(uint vertex : SV_VertexID)
{
    const GizmoTriangleData triangleData = g_Triangles[vertex / 3];
    const uint corner = vertex % 3;
    const float3 relative = corner == 0 ? triangleData.a : (corner == 1 ? triangleData.b : triangleData.c);

    Varyings output;
    output.position = mul(g_View.viewProjection, float4(relative, 1.0));
    output.color = triangleData.color;
    output.depthMode = triangleData.depthMode;
    return output;
}

float4 mainPS(Varyings input) : SV_Target0
{
    return ShadeGizmo(input.color, input.depthMode, input.position.xy, input.position.z);
}
