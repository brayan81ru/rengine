#include <Import/MaterialImporter.h>

#include <RealityCore/Platform/Utf8.h>

#include <assimp/GltfMaterial.h>
#include <assimp/material.h>

#include <cmath>
#include <cstdint>
#include <initializer_list>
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

core::MaterialAddressMode ToAddressMode(int mode) noexcept
{
    switch (mode)
    {
    case aiTextureMapMode_Mirror:
        return core::MaterialAddressMode::MirroredRepeat;
    case aiTextureMapMode_Clamp:
    case aiTextureMapMode_Decal:
        return core::MaterialAddressMode::ClampToEdge;
    default:
        return core::MaterialAddressMode::Repeat;
    }
}

std::string Reference(const aiMaterial& material, aiTextureType type)
{
    aiString path;
    return material.Get(AI_MATKEY_TEXTURE(type, 0), path) == aiReturn_SUCCESS ? std::string(path.C_Str())
                                                                              : std::string();
}

// Adds the first texture of a type, if there is one.
void AddTexture(const aiMaterial& material, aiTextureType type, MaterialTextureSlot slot, const std::string& label,
                SourceFormat format, ImportedMaterial& result, CookReport& report)
{
    ImportedTexture texture;
    texture.slot = slot;
    texture.reference = Reference(material, type);
    if (texture.reference.empty())
    {
        return;
    }
    int value = 0;
    if (material.Get(AI_MATKEY_MAPPINGMODE_U(type, 0), value) == aiReturn_SUCCESS)
    {
        texture.addressU = ToAddressMode(value);
    }
    if (material.Get(AI_MATKEY_MAPPINGMODE_V(type, 0), value) == aiReturn_SUCCESS)
    {
        texture.addressV = ToAddressMode(value);
    }
    if (format == SourceFormat::Glb)
    {
        constexpr int kGltfNearest = 9728;
        if (material.Get(AI_MATKEY_GLTF_MAPPINGFILTER_MAG(type, 0), value) == aiReturn_SUCCESS && value == kGltfNearest)
        {
            texture.filter = core::MaterialFilter::Nearest;
        }
        if (material.Get(AI_MATKEY_UVWSRC(type, 0), value) == aiReturn_SUCCESS)
        {
            if (value != 0 && value != 1)
            {
                report.AddWarning("a texture of the material " + label +
                                  " uses texture coordinates other than the first two sets: it is left out");
                return;
            }
            texture.texCoordSet = static_cast<std::uint8_t>(value);
        }
        aiUVTransform transform;
        if (material.Get(AI_MATKEY_UVTRANSFORM(type, 0), transform) == aiReturn_SUCCESS)
        {
            report.AddWarning("the texture transform of the material " + label + " is not applied");
        }
    }
    result.textures.push_back(std::move(texture));
}

void ImportTextures(const aiMaterial& material, const std::string& label, SourceFormat format,
                    ImportedMaterial& result, CookReport& report)
{
    const auto add = [&](aiTextureType type, MaterialTextureSlot slot) {
        AddTexture(material, type, slot, label, format, result, report);
    };
    const auto leftOut = [&](std::initializer_list<aiTextureType> types) {
        for (const aiTextureType type : types)
        {
            if (material.GetTextureCount(type) != 0)
            {
                report.AddWarning("the material " + label + " has textures that Core_PBR does not use: they are left out");
                return;
            }
        }
    };

    if (format == SourceFormat::Glb)
    {
        add(aiTextureType_BASE_COLOR, MaterialTextureSlot::BaseColor);
        add(aiTextureType_GLTF_METALLIC_ROUGHNESS, MaterialTextureSlot::MetallicRoughness);
        add(aiTextureType_NORMALS, MaterialTextureSlot::Normal);
        add(aiTextureType_LIGHTMAP, MaterialTextureSlot::Occlusion);
        add(aiTextureType_EMISSIVE, MaterialTextureSlot::Emissive);
        leftOut({aiTextureType_SPECULAR, aiTextureType_SHEEN, aiTextureType_CLEARCOAT, aiTextureType_TRANSMISSION,
                 aiTextureType_ANISOTROPY});
        return;
    }

    add(aiTextureType_DIFFUSE, MaterialTextureSlot::BaseColor);
    add(aiTextureType_EMISSIVE, MaterialTextureSlot::Emissive);
    if (material.GetTextureCount(aiTextureType_NORMALS) != 0)
    {
        add(aiTextureType_NORMALS, MaterialTextureSlot::Normal);
    }
    else
    {
        add(aiTextureType_HEIGHT, MaterialTextureSlot::Bump);
    }
    // map_Pm and map_Pr are usable when they name one image packed as glTF does.
    const std::string metallic = Reference(material, aiTextureType_METALNESS);
    const std::string roughness = Reference(material, aiTextureType_DIFFUSE_ROUGHNESS);
    if (!metallic.empty() && metallic == roughness)
    {
        add(aiTextureType_DIFFUSE_ROUGHNESS, MaterialTextureSlot::MetallicRoughness);
    }
    else if (!metallic.empty() || !roughness.empty())
    {
        report.AddWarning("the material " + label +
                          " has separate metallic and roughness maps, which are not packed yet: they are left out");
    }
    const std::string opacity = Reference(material, aiTextureType_OPACITY);
    if (!opacity.empty() && opacity != Reference(material, aiTextureType_DIFFUSE))
    {
        leftOut({aiTextureType_OPACITY});
    }
    leftOut({aiTextureType_AMBIENT, aiTextureType_SPECULAR, aiTextureType_SHININESS, aiTextureType_DISPLACEMENT,
             aiTextureType_REFLECTION});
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
    ImportTextures(material, label, format, result, report);
    if (format == SourceFormat::Obj)
    {
        // An MTL gives no factor for a map that stands alone: it must not multiply it away.
        for (const ImportedTexture& texture : result.textures)
        {
            if (texture.slot == MaterialTextureSlot::MetallicRoughness &&
                material.Get(AI_MATKEY_METALLIC_FACTOR, value) != aiReturn_SUCCESS)
            {
                result.metallic = 1.0f;
            }
            if (texture.slot == MaterialTextureSlot::Emissive && result.emissive[0] == 0.0f &&
                result.emissive[1] == 0.0f && result.emissive[2] == 0.0f)
            {
                result.emissive[0] = result.emissive[1] = result.emissive[2] = 1.0f;
            }
        }
    }
    return result;
}

} // namespace reality::cooker
