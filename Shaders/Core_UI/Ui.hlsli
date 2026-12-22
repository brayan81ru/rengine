// What the two shaders of renderer::UiPass share.
#ifndef REALITY_CORE_UI_UI_HLSLI
#define REALITY_CORE_UI_UI_HLSLI

#include "Bindless/Bindless.hlsli"
#include "Common/Srgb.hlsli"

// ShaderTypes/UiQuadData.h, where each field is explained: the build fails if their layouts differ.
struct UiQuadData
{
    float4 rect;
    float4 uv;
    float4 clip;
    float4 color;
    float rotation;
    uint texture;
    float distanceRange;
    uint filter;
};

// ShaderTypes/UiConstants.h, with the same rule.
struct UiConstants
{
    float2 inverseOutputExtent;
    uint firstQuad;
    uint isOutputSrgb;
};
[[vk::push_constant]] UiConstants g_Constants;

// The values of renderer::UiFilter.
static const uint UI_FILTER_LINEAR = 0;
static const uint UI_FILTER_NEAREST = 1;
static const uint UI_FILTER_COUNT = 2;

[[vk::binding(0, BINDLESS_FIRST_REGULAR_SET)]] StructuredBuffer<UiQuadData> g_Quads;
[[vk::binding(1, BINDLESS_FIRST_REGULAR_SET)]] SamplerState g_UiSamplers[UI_FILTER_COUNT];

struct UiVaryings
{
    float4 position : SV_Position;
    float2 uv : TEXCOORD0;
    nointerpolation uint quad : QUAD; // In g_Quads.
};

// vertex: from 0 to 5, two triangles of the corners 0 1 2 and 1 2 3. Bit 0: right. Bit 1: bottom.
UiVaryings MakeUiVertex(uint vertex, uint instance)
{
    const uint quadIndex = g_Constants.firstQuad + instance;
    const UiQuadData quad = g_Quads[quadIndex];
    const uint index = vertex < 3 ? vertex : vertex - 2;
    const float2 corner = float2(index & 1, index >> 1);

    float2 pixel = quad.rect.xy + corner * quad.rect.zw;
    // Without a rotation it is not computed: cos(0) may not be exactly 1, and the texels would not match the pixels.
    if (quad.rotation != 0.0)
    {
        const float2 offset = (corner - 0.5) * quad.rect.zw;
        const float s = sin(quad.rotation);
        const float c = cos(quad.rotation);
        // Clockwise, because +Y is down.
        pixel = quad.rect.xy + quad.rect.zw * 0.5 + float2(c * offset.x - s * offset.y, s * offset.x + c * offset.y);
    }
    const float2 ndc = pixel * g_Constants.inverseOutputExtent * 2.0 - 1.0;

    UiVaryings output;
    // NVRHI flips the viewport of Vulkan: +Y is up in clip space.
    output.position = float4(ndc.x, -ndc.y, 0.0, 1.0);
    output.uv = quad.uv.xy + corner * quad.uv.zw;
    output.quad = quadIndex;
    return output;
}

// What the pass blends with ONE, INV_SRC_ALPHA. color: linear and not premultiplied. position: SV_Position.xy. clip:
// that of the quad. Only the pixels whose center is inside are drawn. It is not a scissor, to keep the batch.
// Source of the premultiplied blend: Porter and Duff, "Compositing Digital Images", SIGGRAPH 1984.
float4 FinishUi(float4 color, float2 position, float4 clip)
{
    if (any(position < clip.xy) || any(position >= clip.zw))
    {
        return 0.0;
    }
    color = saturate(color);
    if (g_Constants.isOutputSrgb == 0)
    {
        color.rgb = LinearToSrgb(color.rgb);
    }
    return float4(color.rgb * color.a, color.a);
}

#endif // REALITY_CORE_UI_UI_HLSLI
