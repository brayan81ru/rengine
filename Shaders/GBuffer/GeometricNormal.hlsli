// The normal of the triangle that a pixel shows, from the depth: the G-buffer only has the one of shading.
#ifndef REALITY_GBUFFER_GEOMETRIC_NORMAL_HLSLI
#define REALITY_GBUFFER_GEOMETRIC_NORMAL_HLSLI

#include "Scene/View.hlsli"

// Which of the two neighbors of a pixel, along one axis, is on its same surface. Depth is linear on the screen over a
// plane, so the two texels of a side say which depth the pixel should have: the side that guesses best is chosen.
struct DepthNeighbor
{
    int side; // -1 or 1.
    float depth;
    float error; // Of the guess. As depth, 0 is infinitely far.
};

DepthNeighbor ChooseDepthNeighbor(Texture2D<float> depthTexture, int2 pixel, int2 axis, int size, float depth)
{
    // Out of the image, Load gives 0, which would be a plane if the pixel were at infinity too.
    const int place = dot(pixel, axis);
    const float2 before = float2(depthTexture.Load(int3(pixel - axis, 0)), depthTexture.Load(int3(pixel - 2 * axis, 0)));
    const float2 after = float2(depthTexture.Load(int3(pixel + axis, 0)), depthTexture.Load(int3(pixel + 2 * axis, 0)));
    const float beforeError = place >= 2 ? abs(2.0 * before.x - before.y - depth) : 2.0 * depth;
    const float afterError = place + 2 < size ? abs(2.0 * after.x - after.y - depth) : 2.0 * depth;
    DepthNeighbor neighbor;
    neighbor.side = beforeError < afterError ? -1 : 1;
    neighbor.depth = beforeError < afterError ? before.x : after.x;
    neighbor.error = min(beforeError, afterError);
    return neighbor;
}

// position: of the pixel, relative to the camera, and depth: the one that it has. shadingNormal: what is returned where
// the depth says nothing, in what is only a pixel or two wide.
//
// Source: the reconstruction with five texels for each axis is of atyuwen, "Accurate Normal Reconstruction from Depth
// Buffer", 2021.
float3 GetGeometricNormal(ViewConstants view, Texture2D<float> depthTexture, int2 pixel, float depth, float3 position,
                          float3 shadingNormal)
{
    const int2 size = int2(view.extent);
    const DepthNeighbor x = ChooseDepthNeighbor(depthTexture, pixel, int2(1, 0), size.x, depth);
    const DepthNeighbor y = ChooseDepthNeighbor(depthTexture, pixel, int2(0, 1), size.y, depth);

    const float2 center = float2(pixel) + 0.5;
    const float4 rayX = GetPixelRay(view, center + float2(x.side, 0.0));
    const float4 rayY = GetPixelRay(view, center + float2(0.0, y.side));
    // What the guess may fail on a surface that is curved, as the distance between two pixels: with more, it is an edge.
    const float pixelSize = length(GetPositionOnRay(rayX, depth) - position);
    const float allowed = 2.0 * depth * pixelSize / length(position);
    if (max(x.error, y.error) > allowed || min(x.depth, y.depth) <= 0.0)
    {
        return shadingNormal;
    }
    const float3 alongX = (GetPositionOnRay(rayX, x.depth) - position) * x.side;
    const float3 alongY = (GetPositionOnRay(rayY, y.depth) - position) * y.side;
    // +Y goes down on the screen.
    const float3 normal = normalize(cross(alongY, alongX));
    return dot(normal, position) > 0.0 ? -normal : normal;
}

#endif // REALITY_GBUFFER_GEOMETRIC_NORMAL_HLSLI
