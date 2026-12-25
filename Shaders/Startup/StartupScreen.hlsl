// The progress of the start, with the colors and the images of the game: renderer::StartupScreen.
#include "Common/Fullscreen.hlsli"
#include "Common/Srgb.hlsli"

// ShaderTypes/StartupScreenConstants.h: the build fails if their layouts differ.
struct StartupScreenConstants
{
    float4 backgroundColor;
    float4 trackColor;
    float4 barColor;
    float4 barRect;
    float4 logoRect;
    float2 outputExtent;
    float2 backgroundScale;
    float progress;
    uint hasBackground;
    uint hasLogo;
    uint isOutputSrgb;
};
[[vk::push_constant]] StartupScreenConstants g_Constants;

[[vk::binding(0, 0)]] Texture2D<float4> g_Background;
[[vk::binding(1, 0)]] Texture2D<float4> g_Logo;
[[vk::binding(2, 0)]] SamplerState g_LinearClamp;

// How much of the pixel is inside a horizontal bar with round ends. offset: from its center, in pixels.
// Source: Inigo Quilez, "2D distance functions", sdRoundedBox, https://iquilezles.org/articles/distfunctions2d/
float GetBarCoverage(float2 offset, float2 halfSize)
{
    const float radius = min(halfSize.x, halfSize.y);
    const float2 corner = abs(offset) - halfSize + radius;
    const float distance = min(max(corner.x, corner.y), 0.0) + length(max(corner, 0.0)) - radius;
    return saturate(0.5 - distance);
}

FullscreenVaryings mainVS(uint vertex : SV_VertexID)
{
    return MakeFullscreenVertex(vertex, 0.0);
}

float4 mainPS(FullscreenVaryings input) : SV_Target0
{
    float3 color = g_Constants.backgroundColor.rgb;
    if (g_Constants.hasBackground != 0)
    {
        const float2 uv = 0.5 + (input.uv - 0.5) * g_Constants.backgroundScale;
        const float4 image = g_Background.SampleLevel(g_LinearClamp, uv, 0.0);
        color = lerp(color, image.rgb, image.a);
    }

    const float2 pixel = input.uv * g_Constants.outputExtent;
    if (g_Constants.hasLogo != 0)
    {
        const float2 offset = (pixel - g_Constants.logoRect.xy) / g_Constants.logoRect.zw;
        if (all(abs(offset) <= 1.0))
        {
            // The level of its size on the screen: it is usually smaller than the image.
            float2 texels;
            float levels;
            g_Logo.GetDimensions(0, texels.x, texels.y, levels);
            const float level = max(log2(texels.y / (2.0 * g_Constants.logoRect.w)), 0.0);
            const float4 logo = g_Logo.SampleLevel(g_LinearClamp, 0.5 + 0.5 * offset, level);
            color = lerp(color, logo.rgb, logo.a);
        }
    }

    const float2 barOffset = pixel - g_Constants.barRect.xy;
    const float2 barHalfSize = g_Constants.barRect.zw;
    const float bar = GetBarCoverage(barOffset, barHalfSize);
    // The end of the progress is straight, with one pixel of antialiasing, and cut by the shape of the bar.
    const float progressEnd = (2.0 * g_Constants.progress - 1.0) * barHalfSize.x;
    const float done = g_Constants.progress > 0.0 ? saturate(progressEnd - barOffset.x + 0.5) : 0.0;
    const float4 barColor = lerp(g_Constants.trackColor, g_Constants.barColor, done);
    color = saturate(lerp(color, barColor.rgb, bar * barColor.a));
    return float4(g_Constants.isOutputSrgb != 0 ? color : LinearToSrgb(color), 1.0);
}
