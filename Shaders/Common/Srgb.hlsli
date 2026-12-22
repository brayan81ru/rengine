// The transfer function of sRGB, for targets whose format does not apply it.
// Source: IEC 61966-2-1:1999.
#ifndef REALITY_COMMON_SRGB_HLSLI
#define REALITY_COMMON_SRGB_HLSLI

// Both, of values in [0, 1].
float3 LinearToSrgb(float3 color)
{
    return select(color <= 0.0031308, color * 12.92, 1.055 * pow(abs(color), 1.0 / 2.4) - 0.055);
}

float3 SrgbToLinear(float3 code)
{
    return select(code <= 0.04045, code / 12.92, pow(abs(code + 0.055) / 1.055, 2.4));
}

#endif // REALITY_COMMON_SRGB_HLSLI
