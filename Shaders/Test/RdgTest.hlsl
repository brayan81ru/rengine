// The passes of the test frame of the render graph. Not used by the runtime.
[[vk::binding(0, 0)]] [[vk::image_format("rgba8")]] RWTexture2D<float4> g_Target;
[[vk::binding(1, 0)]] Texture2D<float4> g_Color;
[[vk::binding(2, 0)]] Texture2D<float> g_Depth;

// Red and green are the coordinates of the texel.
[numthreads(8, 8, 1)]
void WriteCS(uint3 id : SV_DispatchThreadID)
{
    g_Target[id.xy] = float4(id.x / 255.0, id.y / 255.0, 0.0, 1.0);
}

// Reads what WriteCS left, so it needs a barrier between the two dispatches.
[numthreads(8, 8, 1)]
void IncrementCS(uint3 id : SV_DispatchThreadID)
{
    g_Target[id.xy] = g_Target[id.xy] + float4(0.0, 0.0, 64.0 / 255.0, 0.0);
}

// A triangle that covers the screen, at depth 0.5.
float4 FullscreenVS(uint vertex : SV_VertexID) : SV_Position
{
    const float2 uv = float2((vertex << 1) & 2, vertex & 2);
    return float4(uv * 2.0 - 1.0, 0.5, 1.0);
}

// Red and green of the color, and the depth in blue.
float4 CompositePS(float4 position : SV_Position) : SV_Target0
{
    const int3 texel = int3(position.xy, 0);
    const float4 color = g_Color.Load(texel);
    return float4(color.r, color.g, g_Depth.Load(texel) + color.b, 1.0);
}

struct SolidConstants
{
    float4 color;
};
[[vk::push_constant]] SolidConstants g_Solid;

float4 SolidPS() : SV_Target0
{
    return g_Solid.color;
}

// The green of the source in blue, to add to what is already there.
float4 SamplePS(float4 position : SV_Position) : SV_Target0
{
    return float4(0.0, 0.0, g_Color.Load(int3(position.xy, 0)).g, 0.0);
}
