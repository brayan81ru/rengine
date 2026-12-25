#ifndef REALITY_COMMON_NOISE_HLSLI
#define REALITY_COMMON_NOISE_HLSLI

// In [0, 1). Neighbors are very different, so a small filter averages it well. pixel: of SV_Position.
// Source: Jimenez, "Next Generation Post Processing in Call of Duty: Advanced Warfare", SIGGRAPH 2014.
float InterleavedGradientNoise(float2 pixel)
{
    return frac(52.9829189 * frac(dot(pixel, float2(0.06711056, 0.00583715))));
}

#endif // REALITY_COMMON_NOISE_HLSLI
