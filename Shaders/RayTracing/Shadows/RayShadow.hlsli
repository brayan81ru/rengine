// What the passes of renderer::RayTracedShadows share.
#ifndef REALITY_RAY_TRACING_RAY_SHADOW_HLSLI
#define REALITY_RAY_TRACING_RAY_SHADOW_HLSLI

// ShaderTypes/RayShadowConstants.h, where each field is explained: the build fails if their layouts differ.
struct RayShadowConstants
{
    float3 toLight;
    float tanAngularRadius;
    float receiverError;
    float coneSpread;
    float maxFilterRadius;
    float maxHistory;
    float clampScale;
    uint frame;
    uint hasHistory;
    uint iteration;
    float nearPlane;
};

static const uint GROUP_SIZE = 8; // Also the side of a tile. kGroupSize of RayTracedShadows.cpp.

// What the pixels of a tile see of the Sun, as bits. Pixels that do not face it say nothing.
static const uint TILE_LIT = 1;
static const uint TILE_IN_SHADOW = 2;
static const uint TILE_MIXED = TILE_LIT | TILE_IN_SHADOW;

// In y of the trace and of the filtered image: the shading normal does not face the Sun, so there is no ray.
static const float NOT_FACING = -1.0;

// Radius of the blur, of that of the penumbra. The rays already spread over all of it, and the blur widens the result: with
// 0.6 and the second iteration, by about a fifth.
static const float BLUR_SCALE = 0.6;
// Least cosine to the light: how long a penumbra may be on a surface that the light grazes.
static const float MIN_LIGHT_COSINE = 0.15;

// Source: Jimenez, "Next Generation Post Processing in Call of Duty: Advanced Warfare", SIGGRAPH 2014. Noise whose
// neighbors are very different, so a small filter averages it well.
float InterleavedGradientNoise(float2 pixel)
{
    return frac(52.9829189 * frac(dot(pixel, float2(0.06711056, 0.00583715))));
}

// The point of that index of a low discrepancy sequence in the square, moved by offset.
// Source: Roberts, "The Unreasonable Effectiveness of Quasirandom Sequences", 2018.
float2 GetR2Point(uint index, float2 offset)
{
    return frac(offset + float(index) * float2(0.7548776662, 0.5698402909));
}

#endif // REALITY_RAY_TRACING_RAY_SHADOW_HLSLI
