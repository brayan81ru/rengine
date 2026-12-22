// The BRDF of the materials: the standard model of Filament with high quality. Only pure functions.
//
// Adapted from Google Filament v1.82.0, shaders/src/surface_brdf.fs, surface_material.fs, surface_shading_lit.fs and
// surface_shading_model_standard.fs. Copyright (C) The Android Open Source Project, Apache License 2.0
// (http://www.apache.org/licenses/LICENSE-2.0). Rewritten in HLSL for this engine: see third_party/NOTICES.md.
// Explained in "Physically Based Rendering in Filament", https://google.github.io/filament/Filament.md.html
#ifndef REALITY_CORE_PBR_BRDF_HLSLI
#define REALITY_CORE_PBR_BRDF_HLSLI

static const float BRDF_PI = 3.14159265358979323846;
static const float BRDF_MIN_PERCEPTUAL_ROUGHNESS = 0.045; // Of Filament on desktop.
static const float BRDF_MIN_NOV = 1e-4;

// What the lobes need of a surface.
struct BrdfParameters
{
    float3 diffuseColor;
    float perceptualRoughness;
    float3 f0; // Reflectance at normal incidence.
    float f90; // And at grazing angles.
    float roughness; // The alpha of GGX.
};

float Pow5(float x)
{
    const float x2 = x * x;
    return x2 * x2 * x;
}

// Zero stays zero.
float3 BrdfNormalize(float3 v)
{
    return v * rsqrt(max(dot(v, v), 1e-30));
}

// Lagarde and de Rousiers, "Moving Frostbite to PBR", SIGGRAPH 2014: a reflectance of 0.5 is an f0 of 4 %, and the
// lowest f0 of real materials is 2 %, so what is below fades f90, as if it was occluded.
BrdfParameters MakeBrdfParameters(float3 baseColor, float metallic, float reflectance, float perceptualRoughness)
{
    BrdfParameters result;
    result.diffuseColor = baseColor * (1.0 - metallic);
    result.f0 = lerp(0.16 * reflectance * reflectance, baseColor, metallic);
    result.f90 = saturate(dot(result.f0, 50.0 * 0.33));
    result.perceptualRoughness = clamp(perceptualRoughness, BRDF_MIN_PERCEPTUAL_ROUGHNESS, 1.0);
    result.roughness = result.perceptualRoughness * result.perceptualRoughness;
    return result;
}

// Walter et al., "Microfacet Models for Refraction through Rough Surfaces", EGSR 2007.
// NxH: cross(n, h). Its squared length is 1 - NoH^2 without the cancellation near 1, which with the lowest roughness
// is an error of several percent even in 32 bits. Filament only needs it on mobile, in 16 bits.
float DistributionGgx(float roughness, float NoH, float3 NxH)
{
    const float a = NoH * roughness;
    // Filament limits it to 453.5 for 16-bit floats. It lowers the peak only below a perceptual roughness of 0.047.
    const float k = min(roughness / (dot(NxH, NxH) + a * a), 453.5);
    return k * k / BRDF_PI;
}

// Height-correlated masking and shadowing, over 4 * NoV * NoL.
// Heitz, "Understanding the Masking-Shadowing Function in Microfacet-Based BRDFs", JCGT 3(2), 2014.
float VisibilitySmithGgxCorrelated(float roughness, float NoV, float NoL)
{
    const float a2 = roughness * roughness;
    const float lambdaV = NoL * sqrt((NoV - a2 * NoV) * NoV + a2);
    const float lambdaL = NoV * sqrt((NoL - a2 * NoL) * NoL + a2);
    return 0.5 / max(lambdaV + lambdaL, 0.0000077); // The largest result fits in 16 bits, as in Filament.
}

// Schlick, "An Inexpensive BRDF Model for Physically-Based Rendering", Eurographics 1994.
float3 FresnelSchlick(float3 f0, float f90, float VoH)
{
    return f0 + (f90 - f0) * Pow5(1.0 - VoH);
}

// For the energy that is lost because only one bounce between microfacets is simulated.
// dfg: of renderer::DfgLut.
// Lagarde and Golubev, "Practical multiple scattering compensation for microfacet models", 2018.
float3 GetEnergyCompensation(float3 f0, float2 dfg)
{
    return 1.0 + f0 * (1.0 / dfg.g - 1.0);
}

// Both lobes, without NoL. All the vectors are normalized, and NoV is at least BRDF_MIN_NOV.
float3 SpecularBrdf(BrdfParameters brdf, float3 n, float3 v, float3 l, float NoV, float NoL)
{
    const float3 h = BrdfNormalize(v + l);
    const float NoH = saturate(dot(n, h));
    const float LoH = saturate(dot(l, h));
    return DistributionGgx(brdf.roughness, NoH, cross(n, h)) * VisibilitySmithGgxCorrelated(brdf.roughness, NoV, NoL) *
           FresnelSchlick(brdf.f0, brdf.f90, LoH);
}

float3 DiffuseBrdf(BrdfParameters brdf)
{
    return brdf.diffuseColor / BRDF_PI; // Lambert.
}

#endif // REALITY_CORE_PBR_BRDF_HLSLI
