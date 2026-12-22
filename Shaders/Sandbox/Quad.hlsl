// A textured rectangle of Apps/Sandbox, with the texture chosen by its bindless index.
#include "Bindless/Bindless.hlsli"

// QuadConstants in QuadRenderer.cpp: the build fails if their layouts differ.
struct Quad
{
    float4 rect; // Normalized device coordinates: left, top, width, height (downwards).
    uint textureIndex;
    float border; // Width of the white frame, in texture coordinates.
};
[[vk::push_constant]] Quad g_Quad;

[[vk::binding(0, BINDLESS_FIRST_REGULAR_SET)]] SamplerState g_Sampler;

struct Varyings
{
    float4 position : SV_Position;
    float2 uv : TEXCOORD0;
};

// Two triangles without vertex buffers.
Varyings mainVS(uint vertex : SV_VertexID)
{
    static const float2 kCorners[6] = {
        float2(0, 0), float2(1, 0), float2(0, 1),
        float2(0, 1), float2(1, 0), float2(1, 1),
    };
    Varyings output;
    output.uv = kCorners[vertex];
    output.position = float4(g_Quad.rect.x + output.uv.x * g_Quad.rect.z,
                             g_Quad.rect.y - output.uv.y * g_Quad.rect.w, 0.0, 1.0);
    return output;
}

float4 mainPS(Varyings input) : SV_Target0
{
    const float2 edge = min(input.uv, 1.0 - input.uv);
    if (min(edge.x, edge.y) < g_Quad.border)
    {
        return float4(1.0, 1.0, 1.0, 1.0);
    }
    // Uniform for the whole draw: no NonUniformResourceIndex needed.
    return g_BindlessTextures2D[g_Quad.textureIndex].Sample(g_Sampler, input.uv);
}
