// The material of glTF 2.0: core::CorePbrMaterial, where each parameter is explained.
// Source: https://registry.khronos.org/glTF/specs/2.0/glTF-2.0.html#materials
#include "Core_PBR/ShaderBase.hlsli"
#include "Core_PBR/MaterialParameters.hlsli"

void EvaluateMaterial(MaterialInput input, MaterialParameters parameters, inout MaterialSurface surface)
{
    const float4 baseColor = parameters.BaseColorFactor * input.color *
                             SampleMaterialTexture(parameters.BaseColorTexture, input.texCoords);
    surface.baseColor = baseColor.rgb;
    surface.opacity = baseColor.a;

    // Only X and Y are stored. The scale does not change Z.
    const float2 xy = SampleMaterialTexture(parameters.NormalTexture, input.texCoords).xy * 2.0 - 1.0;
    surface.normal = float3(xy * parameters.NormalScale, sqrt(saturate(1.0 - dot(xy, xy))));

    const float4 metallicRoughness = SampleMaterialTexture(parameters.MetallicRoughnessTexture, input.texCoords);
    surface.roughness = parameters.RoughnessFactor * metallicRoughness.g;
    surface.metallic = parameters.MetallicFactor * metallicRoughness.b;
    surface.reflectance = parameters.Reflectance;
    surface.occlusion =
        lerp(1.0, SampleMaterialTexture(parameters.OcclusionTexture, input.texCoords).r, parameters.OcclusionStrength);
    surface.emission =
        parameters.EmissiveFactor * SampleMaterialTexture(parameters.EmissiveTexture, input.texCoords).rgb;
}

#include "Material/SurfacePasses.hlsli"
