// The BRDF of the materials: the standard model of Filament with high quality. Only pure functions.
//
// Adapted from Google Filament v1.82.0, shaders/src/surface_brdf.fs, surface_material.fs, surface_shading_lit.fs and
// surface_shading_model_standard.fs. Copyright (C) The Android Open Source Project, Apache License 2.0
// (http://www.apache.org/licenses/LICENSE-2.0). Rewritten in HLSL for this engine: see third_party/NOTICES.md.
// Explained in "Physically Based Rendering in Filament", https://google.github.io/filament/Filament.md.html
//
// It deviates from Filament on purpose when metallic is between 0 and 1. Filament interpolates the parameters, f0 and
// the diffuse color, and shades once: the diffuse then loses its share of metal and, on top of it, the reflectance of
// that raised f0, so up to 24 % of the light disappears (a white surface with metallic 0.5). Here the surface is shaded
// as a dielectric, metallic 0, and as a metal, metallic 1, each with its own f0, f90, diffuse and energy compensation,
// and the light of both is interpolated: a mixture of two materials that keep the energy keeps it too. It is what glTF
// 2.0 specifies, appendix B.1: mix(dielectric_brdf, metal_brdf, metallic). With 0 and 1 the result is the one of
// Filament. Only the reflectances are evaluated twice, once for each pixel and not for each light, because the rest does
// not depend on f0. That costs so little that there is no branch for 0 and 1.
#ifndef REALITY_CORE_PBR_BRDF_HLSLI
#define REALITY_CORE_PBR_BRDF_HLSLI

static const float BRDF_PI = 3.14159265358979323846;
static const float BRDF_MIN_PERCEPTUAL_ROUGHNESS = 0.045; // Of Filament on desktop.
static const float BRDF_MIN_NOV = 1e-4;

struct SpecularReflectance
{
    float3 f0; // At normal incidence.
    float3 f90; // And at grazing angles.
};

// What the lobes need of a surface.
struct BrdfParameters
{
    float3 diffuseColor; // Only the dielectric has diffuse: already multiplied by its share, 1 - metallic.
    float perceptualRoughness;
    SpecularReflectance dielectric;
    SpecularReflectance metal;
    float metallic; // The share of the metal.
    float roughness; // The alpha of GGX.
};

// The factors of the specular of each material.
struct EnergyCompensation
{
    float3 dielectric;
    float3 metal;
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
SpecularReflectance MakeSpecularReflectance(float3 f0)
{
    SpecularReflectance result;
    result.f0 = f0;
    result.f90 = saturate(dot(f0, 50.0 * 0.33));
    return result;
}

BrdfParameters MakeBrdfParameters(float3 baseColor, float metallic, float reflectance, float perceptualRoughness)
{
    BrdfParameters result;
    result.diffuseColor = baseColor * (1.0 - metallic);
    result.dielectric = MakeSpecularReflectance(0.16 * reflectance * reflectance);
    result.metal = MakeSpecularReflectance(baseColor);
    result.metallic = metallic;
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
float3 FresnelSchlick(SpecularReflectance reflectance, float VoH)
{
    return reflectance.f0 + (reflectance.f90 - reflectance.f0) * Pow5(1.0 - VoH);
}

// For the energy that is lost because only one bounce between microfacets is simulated.
// dfg: of renderer::DfgLut.
// Lagarde and Golubev, "Practical multiple scattering compensation for microfacet models", 2018.
EnergyCompensation GetEnergyCompensation(BrdfParameters brdf, float2 dfg)
{
    EnergyCompensation result;
    result.dielectric = 1.0 + brdf.dielectric.f0 * (1.0 / dfg.g - 1.0);
    result.metal = 1.0 + brdf.metal.f0 * (1.0 / dfg.g - 1.0);
    return result;
}

// The reflectance of the mixture, with the energy compensation. Schlick is linear in f0 and f90, so shading with it is
// exactly interpolating the specular of both materials: it is not the interpolation of the parameters of Filament.
SpecularReflectance MixReflectance(BrdfParameters brdf, EnergyCompensation energyCompensation)
{
    SpecularReflectance result;
    result.f0 = lerp(brdf.dielectric.f0 * energyCompensation.dielectric, brdf.metal.f0 * energyCompensation.metal,
                     brdf.metallic);
    result.f90 = lerp(brdf.dielectric.f90 * energyCompensation.dielectric, brdf.metal.f90 * energyCompensation.metal,
                      brdf.metallic);
    return result;
}

// The specular lobe, without NoL. reflectance: of MixReflectance. All the vectors are normalized, and NoV is at least
// BRDF_MIN_NOV.
float3 SpecularBrdf(float roughness, SpecularReflectance reflectance, float3 n, float3 v, float3 l, float NoV,
                    float NoL)
{
    const float3 h = BrdfNormalize(v + l);
    const float NoH = saturate(dot(n, h));
    const float LoH = saturate(dot(l, h));
    return DistributionGgx(roughness, NoH, cross(n, h)) * VisibilitySmithGgxCorrelated(roughness, NoV, NoL) *
           FresnelSchlick(reflectance, LoH);
}

float3 DiffuseBrdf(BrdfParameters brdf)
{
    return brdf.diffuseColor / BRDF_PI; // Lambert.
}

// The luminance towards v that a light in the direction l gives, over its illuminance: both lobes, times NoL.
float3 ShadeDirection(BrdfParameters brdf, float3 n, float3 v, float3 l, SpecularReflectance reflectance)
{
    const float NoL = saturate(dot(n, l));
    const float3 specular = SpecularBrdf(brdf.roughness, reflectance, n, v, l, max(dot(n, v), BRDF_MIN_NOV), NoL);
    return (DiffuseBrdf(brdf) + specular) * NoL;
}

#endif // REALITY_CORE_PBR_BRDF_HLSLI
