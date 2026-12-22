#include <Import/MaterialImporter.h>

#include <RealityCore/Platform/Utf8.h>

#include <assimp/GltfMaterial.h>
#include <assimp/material.h>

#include <cmath>
#include <string>
#include <string_view>

namespace reality::cooker
{

namespace
{

// Adding zero turns -0.0 into +0.0.
float Positive(float value) noexcept
{
    return value + 0.0f;
}

bool HasTextures(const aiMaterial& material)
{
    for (int type = aiTextureType_DIFFUSE; type <= AI_TEXTURE_TYPE_MAX; ++type)
    {
        if (material.GetTextureCount(static_cast<aiTextureType>(type)) != 0)
        {
            return true;
        }
    }
    return false;
}

bool AreFinite(const ImportedMaterial& m) noexcept
{
    const float values[] = {m.alphaCutoff, m.baseColor[0], m.baseColor[1], m.baseColor[2], m.baseColor[3],
                            m.metallic, m.roughness, m.normalScale, m.occlusionStrength, m.emissive[0],
                            m.emissive[1], m.emissive[2]};
    for (const float value : values)
    {
        if (!std::isfinite(value))
        {
            return false;
        }
    }
    return true;
}

} // namespace

std::optional<ImportedMaterial> MaterialImporter::Import(const aiMaterial& material, std::size_t index,
                                                         SourceFormat format, CookReport& report)
{
    ImportedMaterial result;
    result.sourceIndex = index;

    aiString name;
    if (material.Get(AI_MATKEY_NAME, name) == aiReturn_SUCCESS)
    {
        result.name = name.C_Str(); // Cuts at a zero, which a file cannot hold.
        if (!core::Utf8::IsValid(result.name))
        {
            report.AddError("the name of a material is not valid UTF-8");
            return std::nullopt;
        }
    }
    const std::string label = result.name.empty() ? "number " + std::to_string(index) : "\"" + result.name + "\"";

    aiColor4D color;
    aiColor3D rgb;
    float value = 0.0f;
    if (format == SourceFormat::Glb)
    {
        if (material.Get(AI_MATKEY_BASE_COLOR, color) == aiReturn_SUCCESS)
        {
            result.baseColor[0] = color.r;
            result.baseColor[1] = color.g;
            result.baseColor[2] = color.b;
            result.baseColor[3] = color.a;
        }
        aiString alphaMode;
        if (material.Get(AI_MATKEY_GLTF_ALPHAMODE, alphaMode) == aiReturn_SUCCESS)
        {
            const std::string_view mode = alphaMode.C_Str();
            if (mode == "MASK")
            {
                result.blendMode = core::MaterialBlendMode::Masked;
                if (material.Get(AI_MATKEY_GLTF_ALPHACUTOFF, value) == aiReturn_SUCCESS)
                {
                    result.alphaCutoff = value;
                }
            }
            else if (mode == "BLEND")
            {
                result.blendMode = core::MaterialBlendMode::Blend;
            }
        }
        if (material.Get(AI_MATKEY_GLTF_TEXTURE_SCALE(aiTextureType_NORMALS, 0), value) == aiReturn_SUCCESS)
        {
            result.normalScale = value;
        }
        if (material.Get(AI_MATKEY_GLTF_TEXTURE_STRENGTH(aiTextureType_LIGHTMAP, 0), value) == aiReturn_SUCCESS)
        {
            result.occlusionStrength = value;
        }
    }
    else
    {
        // MTL: Kd and d; Pm and Pr of its PBR extension, else a rough dielectric. Ns is not converted.
        if (material.Get(AI_MATKEY_COLOR_DIFFUSE, rgb) == aiReturn_SUCCESS)
        {
            result.baseColor[0] = rgb.r;
            result.baseColor[1] = rgb.g;
            result.baseColor[2] = rgb.b;
        }
        if (material.Get(AI_MATKEY_OPACITY, value) == aiReturn_SUCCESS && value < 1.0f)
        {
            result.baseColor[3] = value;
            result.blendMode = core::MaterialBlendMode::Blend;
        }
        result.metallic = 0.0f;
    }

    if (material.Get(AI_MATKEY_METALLIC_FACTOR, value) == aiReturn_SUCCESS)
    {
        result.metallic = value;
    }
    if (material.Get(AI_MATKEY_ROUGHNESS_FACTOR, value) == aiReturn_SUCCESS)
    {
        result.roughness = value;
    }
    if (material.Get(AI_MATKEY_COLOR_EMISSIVE, rgb) == aiReturn_SUCCESS)
    {
        float strength = 1.0f;
        if (material.Get(AI_MATKEY_EMISSIVE_INTENSITY, value) == aiReturn_SUCCESS)
        {
            strength = value;
        }
        result.emissive[0] = rgb.r * strength;
        result.emissive[1] = rgb.g * strength;
        result.emissive[2] = rgb.b * strength;
    }
    int twoSided = 0;
    if (material.Get(AI_MATKEY_TWOSIDED, twoSided) == aiReturn_SUCCESS)
    {
        result.twoSided = twoSided != 0;
    }

    result.alphaCutoff = Positive(result.alphaCutoff);
    result.metallic = Positive(result.metallic);
    result.roughness = Positive(result.roughness);
    result.normalScale = Positive(result.normalScale);
    result.occlusionStrength = Positive(result.occlusionStrength);
    for (float& component : result.baseColor)
    {
        component = Positive(component);
    }
    for (float& component : result.emissive)
    {
        component = Positive(component);
    }
    if (!AreFinite(result) || result.alphaCutoff < 0.0f)
    {
        report.AddError("the material " + label + " has a value that is not finite, or a negative alpha cutoff");
        return std::nullopt;
    }
    if (HasTextures(material))
    {
        report.AddWarning("the textures of the material " + label +
                          " are left out: they are cooked from ticket 4.3 on");
    }
    return result;
}

} // namespace reality::cooker
