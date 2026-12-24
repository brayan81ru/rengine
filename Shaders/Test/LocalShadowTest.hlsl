// The shadow of a point or spot light at some points, for the tests: Tests/RealityRenderer/Gpu/LocalShadowFixture.h.
#include "Shadows/LocalShadows.hlsli"

struct LocalShadowTestPoint
{
    float3 position; // Relative to the camera.
    uint shadow; // PunctualLightData::shadow.
    float3 normal;
    uint reserved0;
};

struct LocalShadowTestResult
{
    float visibility;
    float penumbra;
    uint side;
    float previousBlend;
};

[[vk::binding(0, 0)]] ConstantBuffer<ShadowConstants> g_Shadows;
[[vk::binding(1, 0)]] Texture2DArray<float> g_Atlas;
[[vk::binding(2, 0)]] Texture2DArray<float4> g_Ceilings;
[[vk::binding(3, 0)]] StructuredBuffer<LocalShadowData> g_Lights;
[[vk::binding(4, 0)]] StructuredBuffer<LocalShadowFaceData> g_Faces;
[[vk::binding(5, 0)]] SamplerState g_PointClamp;
[[vk::binding(6, 0)]] StructuredBuffer<LocalShadowTestPoint> g_Points;
[[vk::binding(7, 0)]] RWStructuredBuffer<LocalShadowTestResult> g_Results;

[numthreads(64, 1, 1)]
void mainCS(uint3 thread : SV_DispatchThreadID)
{
    uint count;
    uint stride;
    g_Points.GetDimensions(count, stride);
    if (thread.x >= count)
    {
        return;
    }
    const LocalShadowTestPoint test = g_Points[thread.x];
    LocalShadowTestResult result;
    result.visibility = 1.0;
    result.penumbra = 0.0;
    result.side = 0;
    result.previousBlend = 0.0;
    if (test.shadow != 0xFFFFFFFF)
    {
        const LocalShadowSample shadow =
            GetPunctualShadow(g_Shadows, g_Atlas, g_Ceilings, g_Lights, g_Faces, g_PointClamp, test.shadow, test.position,
                              test.normal, test.normal);
        result.visibility = shadow.visibility;
        result.penumbra = shadow.penumbra;
        const LocalShadowData light = g_Lights[test.shadow];
        result.side = light.faceCount != 0 ? g_Faces[light.firstFace].debugState >> 8 : 0;
        result.previousBlend = light.previousBlend;
    }
    g_Results[thread.x] = result;
}
