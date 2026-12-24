// The shadow of the Sun at some points of the world, with the functions of the image. Comparing images would mix how the
// pixels move with how the shadow does. Not used by the runtime.
#include "Shadows/CascadedShadows.hlsli"

struct ShadowTestPoint
{
    float3 position; // Relative to the camera.
    uint reserved0;
    float3 normal;
    uint reserved1;
};

struct ShadowTestResult
{
    float visibility;
    float casterDistance; // Along the light, to what the texel of the point has: negative, what is behind it.
    uint cascade;
    float blend;
};

[[vk::binding(0, 0)]] ConstantBuffer<ShadowConstants> g_Shadows;
[[vk::binding(1, 0)]] Texture2DArray<float> g_FixedShadowMaps;
[[vk::binding(2, 0)]] SamplerState g_PointClamp;
[[vk::binding(5, 0)]] Texture2DArray<float4> g_ShadowCeilings;
[[vk::binding(6, 0)]] Texture2DArray<float> g_ComposedShadowMaps;
[[vk::binding(3, 0)]] StructuredBuffer<ShadowTestPoint> g_Points;
[[vk::binding(4, 0)]] RWStructuredBuffer<ShadowTestResult> g_Results;

[numthreads(64, 1, 1)]
void mainCS(uint3 id : SV_DispatchThreadID)
{
    uint count;
    uint stride;
    g_Points.GetDimensions(count, stride);
    if (id.x >= count)
    {
        return;
    }
    const ShadowTestPoint test = g_Points[id.x];
    const CascadeChoice choice = ChooseCascade(g_Shadows, length(test.position));
    const ShadowCascadeData cascade = g_Shadows.cascades[min(choice.index, SHADOW_MAX_CASCADES - 1)];
    const float3 position = ToLightSpace(g_Shadows, test.position);
    const int2 texel = int2(floor(GetShadowTexel(g_Shadows, cascade, position)));
    const float stored = cascade.slice < g_Shadows.cascadeCount
        ? g_FixedShadowMaps.Load(int4(texel, cascade.slice, 0))
        : g_ComposedShadowMaps.Load(int4(texel, cascade.slice - g_Shadows.cascadeCount, 0));

    ShadowTestResult result;
    result.visibility = GetSunVisibility(g_Shadows, MakeShadowMapPair(g_Shadows, g_FixedShadowMaps, g_ComposedShadowMaps),
                                         g_ShadowCeilings, g_PointClamp, test.position, test.normal, test.normal);
    result.casterDistance = (stored - cascade.depthOffset) / cascade.depthScale - position.z;
    result.cascade = choice.index;
    result.blend = choice.blend;
    g_Results[id.x] = result;
}
