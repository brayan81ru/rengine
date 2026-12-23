// The triangles of Dear ImGui for renderer::ImGuiRenderer: a texture multiplied by the color of the vertices.
// Source: the backends of Dear ImGui (Omar Cornut, MIT), such as imgui_impl_vulkan. Unlike them, the colors, which are
// in sRGB, are made linear.
#include "Bindless/Bindless.hlsli"
#include "Common/Srgb.hlsli"

// renderer::ImGuiVertex, where each field is explained: the build fails if their layouts differ.
struct ImGuiVertex
{
    float x;
    float y;
    float u;
    float v;
    uint color;
};

// ShaderTypes/ImGuiConstants.h, with the same rule.
struct ImGuiConstants
{
    float2 scale;
    float2 translation;
    uint firstIndex;
    uint texture;
    uint isOutputSrgb;
    uint textureFlags;
};

// Bits of textureFlags, those of ShaderTypes/ImGuiConstants.h.
static const uint TEXTURE_ENCODED = 1;
static const uint TEXTURE_OPAQUE = 2;

[[vk::push_constant]] ImGuiConstants g_Constants;

[[vk::binding(0, BINDLESS_FIRST_REGULAR_SET)]] StructuredBuffer<ImGuiVertex> g_Vertices;
[[vk::binding(1, BINDLESS_FIRST_REGULAR_SET)]] StructuredBuffer<uint> g_Indices;
[[vk::binding(2, BINDLESS_FIRST_REGULAR_SET)]] SamplerState g_ImGuiSampler;

struct ImGuiVaryings
{
    float4 position : SV_Position;
    float2 uv : TEXCOORD0;
    float4 color : COLOR0; // In sRGB, so that gradients are the ones of other applications.
};

ImGuiVaryings mainVS(uint vertex : SV_VertexID)
{
    const ImGuiVertex source = g_Vertices[g_Indices[g_Constants.firstIndex + vertex]];

    ImGuiVaryings output;
    output.position = float4(float2(source.x, source.y) * g_Constants.scale + g_Constants.translation, 0.0, 1.0);
    output.uv = float2(source.u, source.v);
    output.color = float4((source.color >> uint4(0, 8, 16, 24)) & 0xFF) / 255.0;
    return output;
}

// Blended with ONE, INV_SRC_ALPHA.
// Source of the premultiplied blend: Porter and Duff, "Compositing Digital Images", SIGGRAPH 1984.
float4 mainPS(ImGuiVaryings input) : SV_Target0
{
    const float4 vertexColor = saturate(input.color);
    float4 color = float4(SrgbToLinear(vertexColor.rgb), vertexColor.a);
    // The index is the same for the whole draw. Clamped, because images of the engine may have floating point formats.
    float4 texel = saturate(g_BindlessTextures2D[g_Constants.texture].Sample(g_ImGuiSampler, input.uv));
    if ((g_Constants.textureFlags & TEXTURE_ENCODED) != 0)
    {
        texel.rgb = SrgbToLinear(texel.rgb);
    }
    if ((g_Constants.textureFlags & TEXTURE_OPAQUE) != 0)
    {
        texel.a = 1.0;
    }
    color *= texel;
    if (g_Constants.isOutputSrgb == 0)
    {
        color.rgb = LinearToSrgb(color.rgb);
    }
    return float4(color.rgb * color.a, color.a);
}
