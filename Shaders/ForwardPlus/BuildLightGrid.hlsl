// Fills the masks of the grid of lights: renderer::LightGrid. Every cell tests every light: they are few enough, and it
// needs no structure over them.
//
// Sources: Olsson, Billeter and Assarsson, "Clustered Deferred and Forward Shading", HPG 2012; Drobot, "Improved Culling
// for Tiled and Clustered Rendering", SIGGRAPH 2017, for the masks; Wronski, "Cull that cone!", 2017, for the spots.
#include "ForwardPlus/LightGrid.hlsli"
#include "Lighting/PunctualLight.hlsli"

// ShaderTypes/LightGridBuildConstants.h: the build fails if their layouts differ.
struct LightGridBuildConstants
{
    float2 inverseExtent;
};

[[vk::binding(0, 0)]] ConstantBuffer<LightGridConstants> g_Grid;
[[vk::binding(1, 0)]] StructuredBuffer<PunctualLightData> g_Lights;
[[vk::binding(2, 0)]] RWStructuredBuffer<uint> g_Cells;
[[vk::push_constant]] LightGridBuildConstants g_Build;

static const uint GROUP_SIZE = 4;
static const float FARTHEST = 1e30; // Of the last slice, which goes on to infinity.

// A part of a pyramid from the camera: at a distance d, x and y are in the ranges times d.
struct Cell
{
    float2 lowSlope;
    float2 highSlope;
    float nearest;
    float farthest;
};

float GetSliceStart(uint slice)
{
    return exp2((float(slice) - g_Grid.sliceBias) / g_Grid.sliceScale);
}

Cell GetCell(uint3 id)
{
    const float2 firstPixel = float2(id.xy * g_Grid.tileSize);
    const float2 flip = float2(1.0, -1.0);
    const float2 firstNdc = (firstPixel * g_Build.inverseExtent * 2.0 - 1.0) * flip;
    const float2 lastNdc = ((firstPixel + float(g_Grid.tileSize)) * g_Build.inverseExtent * 2.0 - 1.0) * flip;
    const float2 a = (firstNdc + g_Grid.clipToView.zw) * g_Grid.clipToView.xy;
    const float2 b = (lastNdc + g_Grid.clipToView.zw) * g_Grid.clipToView.xy;
    Cell cell;
    cell.lowSlope = min(a, b);
    cell.highSlope = max(a, b);
    cell.nearest = id.z == 0 ? 0.0 : GetSliceStart(id.z);
    cell.farthest = id.z + 1 == g_Grid.gridSize.z ? FARTHEST : GetSliceStart(id.z + 1);
    return cell;
}

bool IsReached(Cell cell, PunctualLightData light)
{
    const float3 center = mul(g_Grid.view, float4(light.position, 1.0)).xyz;
    // Only the part of the cell at the distances of the light, so that the box is smaller, and finite in the last slice.
    const float nearest = max(cell.nearest, -center.z - light.range);
    const float farthest = min(cell.farthest, -center.z + light.range);
    if (nearest > farthest)
    {
        return false;
    }
    const float3 low = float3(min(cell.lowSlope * nearest, cell.lowSlope * farthest), -farthest);
    const float3 high = float3(max(cell.highSlope * nearest, cell.highSlope * farthest), -nearest);
    const float3 outside = center - clamp(center, low, high);
    if (dot(outside, outside) > light.range * light.range)
    {
        return false;
    }
    if (light.cosOuterAngle <= -1.0)
    {
        return true;
    }
    // The cone, of at most 180 degrees, against the sphere around the box. A bit larger: an edge may be as sharp as a
    // step, and rounding must not cut it.
    const float3 middle = (low + high) * 0.5;
    const float radius = length(high - middle) * 1.001 + 1e-4;
    const float3 toMiddle = middle - center;
    const float along = dot(toMiddle, mul((float3x3)g_Grid.view, light.direction));
    const float across = sqrt(max(dot(toMiddle, toMiddle) - along * along, 0.0));
    return light.cosOuterAngle * across - light.sinOuterAngle * along <= radius && along >= -radius;
}

[numthreads(GROUP_SIZE, GROUP_SIZE, GROUP_SIZE)]
void MainCS(uint3 id : SV_DispatchThreadID)
{
    if (any(id >= g_Grid.gridSize))
    {
        return;
    }
    const Cell cell = GetCell(id);
    const uint firstWord = GetLightGridFirstWord(g_Grid, id);
    for (uint word = 0; word < g_Grid.wordsPerCell; ++word)
    {
        const uint first = word * LIGHT_GRID_LIGHTS_PER_WORD;
        const uint count = min(g_Grid.lightCount - first, LIGHT_GRID_LIGHTS_PER_WORD);
        uint mask = 0;
        for (uint i = 0; i < count; ++i)
        {
            mask |= IsReached(cell, g_Lights[first + i]) ? 1u << i : 0u;
        }
        g_Cells[firstWord + word] = mask;
    }
}
