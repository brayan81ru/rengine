// The surface that a material gives to a pixel of a mesh. The G-buffer and the translucent surfaces use the same.
#ifndef REALITY_SCENE_MESH_SURFACE_HLSLI
#define REALITY_SCENE_MESH_SURFACE_HLSLI

#include "GBuffer/GBuffer.hlsli"
#include "Scene/MeshVertex.hlsli"

// Linear, with alpha.
float4 GetBaseColor(MaterialData material, MeshVaryings input)
{
    return material.baseColorFactor * input.color *
           SampleMaterial(material, MATERIAL_SLOT_BASE_COLOR, material.baseColorTexture, input.texCoords, 1.0);
}

// The normal of shading of the front face.
// Source: Mikkelsen, "Simulation of Wrinkled Surfaces Revisited", 2008, and http://www.mikktspace.com: the bitangent
// is computed per pixel, and the interpolated vectors are not normalized.
float3 GetNormal(MaterialData material, MeshVaryings input)
{
    if (material.normalTexture == BINDLESS_INVALID_INDEX)
    {
        return SafeNormalize(input.normal);
    }
    // Only X and Y are stored. As in glTF, the scale does not change Z.
    const float2 xy =
        SampleMaterial(material, MATERIAL_SLOT_NORMAL, material.normalTexture, input.texCoords, 0.5).xy * 2.0 - 1.0;
    const float z = sqrt(saturate(1.0 - dot(xy, xy)));
    const float3 bitangent = cross(input.normal, input.tangent.xyz) * input.tangent.w;
    return SafeNormalize((input.tangent.xyz * xy.x + bitangent * xy.y) * material.normalScale + input.normal * z);
}

// baseColor: of GetBaseColor. In the ranges that the G-buffer can store, so that it is the same with it and without it.
Surface GetSurface(MaterialData material, MeshVaryings input, float3 baseColor, bool isFrontFace)
{
    const float4 metallicRoughness =
        SampleMaterial(material, MATERIAL_SLOT_METALLIC_ROUGHNESS, material.metallicRoughnessTexture, input.texCoords, 1.0);
    const float occlusion =
        SampleMaterial(material, MATERIAL_SLOT_OCCLUSION, material.occlusionTexture, input.texCoords, 1.0).r;

    Surface surface;
    surface.baseColor = saturate(baseColor);
    surface.occlusion = saturate(lerp(1.0, occlusion, material.occlusionStrength));
    surface.roughness = saturate(material.roughnessFactor * metallicRoughness.g);
    surface.metallic = saturate(material.metallicFactor * metallicRoughness.b);
    surface.reflectance = saturate(material.reflectance);
    // The whole normal, after the normal map, as in glTF: a bump seen from behind is a dent.
    surface.normal = GetNormal(material, input);
    if ((material.flags & MATERIAL_FLAG_TWO_SIDED) != 0 && !isFrontFace)
    {
        surface.normal = -surface.normal;
    }
    return surface;
}

// The luminance that it emits, with the exposure.
float3 GetEmission(MaterialData material, MeshVaryings input)
{
    const float3 emissive =
        SampleMaterial(material, MATERIAL_SLOT_EMISSIVE, material.emissiveTexture, input.texCoords, 1.0).rgb;
    return material.emissiveFactor * emissive * g_View.exposure;
}

#endif // REALITY_SCENE_MESH_SURFACE_HLSLI
