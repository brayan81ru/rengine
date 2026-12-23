// The cell of some pixels: the tests compare it with renderer::LightGridLayout. Not used by the runtime.
#include "ForwardPlus/LightGrid.hlsli"

struct LightGridCase
{
    uint2 pixel;
    float viewDistance;
    uint reserved0;
};

[[vk::binding(0, 0)]] StructuredBuffer<LightGridConstants> g_Grids; // Only the first one.
[[vk::binding(1, 0)]] StructuredBuffer<LightGridCase> g_Cases;
[[vk::binding(2, 0)]] RWStructuredBuffer<uint4> g_Results; // The cell and its first word.

[numthreads(64, 1, 1)]
void mainCS(uint3 id : SV_DispatchThreadID)
{
    uint count;
    uint stride;
    g_Cases.GetDimensions(count, stride);
    if (id.x < count)
    {
        const uint3 cell = GetLightGridCell(g_Grids[0], g_Cases[id.x].pixel, g_Cases[id.x].viewDistance);
        g_Results[id.x] = uint4(cell, GetLightGridFirstWord(g_Grids[0], cell));
    }
}
