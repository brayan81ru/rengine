// The environment: how directions map to its textures, and the light that comes from its filtered maps.
//
// Adapted from Google Filament v1.82.0, shaders/src/surface_light_indirect.fs and surface_ambient_occlusion.fs. Copyright
// (C) The Android Open Source Project, Apache License 2.0 (http://www.apache.org/licenses/LICENSE-2.0). See
// third_party/NOTICES.md.
#ifndef REALITY_ENVIRONMENT_ENVIRONMENT_HLSLI
#define REALITY_ENVIRONMENT_ENVIRONMENT_HLSLI

#include "Core_PBR/Brdf.hlsli"

static const uint ENVIRONMENT_IRRADIANCE_COEFFICIENT_COUNT = 9; // Of renderer::EnvironmentMaps.

// ShaderTypes/EnvironmentConstants.h, where each field is explained: the build fails if their layouts differ.
struct EnvironmentConstants
{
    float3 luminance; // With the exposure. Zero: there is no environment.
    float specularMaxLod;
    float2 rotation;
    uint skyTexture;
};

// From world space to the one of the maps: the opposite turn around +Y.
float3 ToEnvironmentSpace(float2 rotation, float3 direction)
{
    return float3(rotation.x * direction.x - rotation.y * direction.z, direction.y,
                  rotation.y * direction.x + rotation.x * direction.z);
}

// Where renderer::EnvironmentProxy has a direction, of any length but zero. Both angles are arctangents: the arccosine
// is not precise near the poles.
float2 GetEquirectangularUv(float3 direction)
{
    const float horizontal = length(direction.xz);
    // Exactly in a pole, every u is right, but the arctangent is not defined.
    const float phi = horizontal > 0.0 ? atan2(direction.x, -direction.z) : 0.0;
    return float2(phi / (2.0 * BRDF_PI) + 0.5, atan2(horizontal, direction.y) / BRDF_PI);
}

// The luminance of a white Lambertian surface: see renderer::EnvironmentMaps.
// Ramamoorthi and Hanrahan, "An Efficient Representation for Irradiance Environment Maps", SIGGRAPH 2001.
float3 EvaluateIrradiance(StructuredBuffer<float4> coefficients, float3 n)
{
    float3 result = coefficients[0].rgb;
    result += coefficients[1].rgb * n.y + coefficients[2].rgb * n.z + coefficients[3].rgb * n.x;
    result += coefficients[4].rgb * (n.y * n.x) + coefficients[5].rgb * (n.y * n.z);
    result += coefficients[6].rgb * (3.0 * n.z * n.z - 1.0);
    result += coefficients[7].rgb * (n.z * n.x) + coefficients[8].rgb * (n.x * n.x - n.y * n.y);
    return max(result, 0.0);
}

// The mip of the specular map. Its inverse is EnvironmentPrefilter::GetPerceptualRoughness.
float GetSpecularLod(float perceptualRoughness, float maxLod)
{
    return maxLod * perceptualRoughness * (2.0 - perceptualRoughness);
}

// The lobe of a rough surface leans towards the normal. The result is not normalized.
// Lagarde and de Rousiers, "Moving Frostbite to PBR", SIGGRAPH 2014.
float3 GetSpecularDominantDirection(float3 n, float3 reflected, float roughness)
{
    return lerp(reflected, n, roughness * roughness);
}

// How much of the specular is left with this ambient occlusion: 1 if there is none.
// Lagarde and de Rousiers, "Moving Frostbite to PBR", SIGGRAPH 2014.
float GetSpecularOcclusion(float NoV, float occlusion, float roughness)
{
    return saturate(pow(NoV + occlusion, exp2(-16.0 * roughness - 1.0)) - 1.0 + occlusion);
}

// The luminance towards v that the environment gives, with the exposure. dfg: of renderer::DfgLut. NoV: at least
// BRDF_MIN_NOV. Between a dielectric and a metal it interpolates the light of both, unlike Filament: see Brdf.hlsli.
// The occlusion does not depend on f0, so it is the same for both.
float3 ShadeEnvironment(EnvironmentConstants environment, TextureCube<float4> specularMap,
                        StructuredBuffer<float4> irradiance, SamplerState linearSampler, BrdfParameters brdf, float3 n,
                        float3 v, float NoV, float occlusion, float2 dfg,
                        EnergyCompensation energyCompensation)
{
    const float3 dielectricReflectance = lerp(dfg.r, dfg.g, brdf.dielectric.f0);
    const float3 metalReflectance = lerp(dfg.r, dfg.g, brdf.metal.f0);
    const float3 reflectance = lerp(dielectricReflectance * energyCompensation.dielectric,
                                    metalReflectance * energyCompensation.metal, brdf.metallic);

    const float3 direction = GetSpecularDominantDirection(n, reflect(-v, n), brdf.roughness);
    const float lod = GetSpecularLod(brdf.perceptualRoughness, environment.specularMaxLod);
    const float3 radiance =
        specularMap.SampleLevel(linearSampler, ToEnvironmentSpace(environment.rotation, direction), lod).rgb;
    const float3 specular = reflectance * radiance * GetSpecularOcclusion(NoV, occlusion, brdf.roughness);

    // What the dielectric does not reflect: the metal has no diffuse. The 1 / pi of Lambert is in the coefficients.
    const float3 diffuse = brdf.diffuseColor * (1.0 - dielectricReflectance) * occlusion *
                           EvaluateIrradiance(irradiance, ToEnvironmentSpace(environment.rotation, n));
    return (specular + diffuse) * environment.luminance;
}

#endif // REALITY_ENVIRONMENT_ENVIRONMENT_HLSLI
