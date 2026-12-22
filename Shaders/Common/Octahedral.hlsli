// Octahedral mapping of unit vectors.
// Source: Cigolle et al., "A Survey of Efficient Representations for Independent Unit Vectors", JCGT 3(2), 2014.
// https://jcgt.org/published/0003/02/01/
#ifndef REALITY_COMMON_OCTAHEDRAL_HLSLI
#define REALITY_COMMON_OCTAHEDRAL_HLSLI

float2 SignNotZero(float2 value)
{
    return float2(value.x >= 0.0 ? 1.0 : -1.0, value.y >= 0.0 ? 1.0 : -1.0);
}

// v: of any length but zero. The result is in [-1, 1].
float2 EncodeOctahedral(float3 v)
{
    const float2 p = v.xy / (abs(v.x) + abs(v.y) + abs(v.z));
    return v.z >= 0.0 ? p : (1.0 - abs(p.yx)) * SignNotZero(p);
}

// Normalized.
float3 DecodeOctahedral(float2 e)
{
    float3 v = float3(e, 1.0 - abs(e.x) - abs(e.y));
    if (v.z < 0.0)
    {
        v.xy = (1.0 - abs(v.yx)) * SignNotZero(v.xy);
    }
    return normalize(v);
}

#endif // REALITY_COMMON_OCTAHEDRAL_HLSLI
