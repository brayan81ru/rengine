// The grid of lights of renderer::LightGrid: which cell a pixel is in. The same as renderer::LightGridLayout.
// Source: Sousa and Geffroy, "The Devil is in the Details: idTech 666", SIGGRAPH 2016, for the exponential slices.
#ifndef REALITY_FORWARD_PLUS_LIGHT_GRID_HLSLI
#define REALITY_FORWARD_PLUS_LIGHT_GRID_HLSLI

// ShaderTypes/LightGridConstants.h, where each field is explained: the build fails if their layouts differ.
struct LightGridConstants
{
    float4x4 view;
    float4 clipToView;
    uint3 gridSize;
    uint tileSize;
    float sliceScale;
    float sliceBias;
    uint lightCount;
    uint wordsPerCell;
};

static const uint LIGHT_GRID_LIGHTS_PER_WORD = 32; // LightGridLayout::kLightsPerWord.

// viewDistance: along the view direction, in meters.
uint3 GetLightGridCell(LightGridConstants grid, uint2 pixel, float viewDistance)
{
    const float slice = floor(log2(max(viewDistance, 1e-30)) * grid.sliceScale + grid.sliceBias);
    return uint3(min(pixel / grid.tileSize, grid.gridSize.xy - 1),
                 uint(clamp(slice, 0.0, float(grid.gridSize.z - 1))));
}

// The first word of the mask of a cell.
uint GetLightGridFirstWord(LightGridConstants grid, uint3 cell)
{
    return ((cell.z * grid.gridSize.y + cell.y) * grid.gridSize.x + cell.x) * grid.wordsPerCell;
}

#endif // REALITY_FORWARD_PLUS_LIGHT_GRID_HLSLI
