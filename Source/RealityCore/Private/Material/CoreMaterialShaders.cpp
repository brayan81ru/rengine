#include <RealityCore/Material/CoreMaterialShaders.h>

#include <RealityCore/Formats/CorePbrMaterial.h>
#include <RealityCore/Material/MaterialShaderRegistry.h>
#include <RealityCore/Reflection/PropertyMetadata.h>

#include <array>
#include <string>
#include <string_view>
#include <utility>

namespace reality::core
{
namespace
{

constexpr std::array<float, 4> kOne{1.0f, 1.0f, 1.0f, 1.0f};

// What a tool shows of a parameter or a texture.
Metadata Describe(std::string_view name, std::string_view tooltip, std::string_view category)
{
    Metadata metadata;
    metadata.emplace(PropertyMetadata::kDisplayName, std::string(name));
    metadata.emplace(PropertyMetadata::kTooltip, std::string(tooltip));
    metadata.emplace(PropertyMetadata::kCategory, std::string(category));
    return metadata;
}

Metadata Limit(Metadata metadata, double minimum, double maximum)
{
    metadata.emplace(PropertyMetadata::kMin, minimum);
    metadata.emplace(PropertyMetadata::kMax, maximum);
    return metadata;
}

Metadata AsColor(Metadata metadata)
{
    metadata.emplace(PropertyMetadata::kColor, true);
    return metadata;
}

ShaderBaseDesc MakeCorePbrBase()
{
    ShaderBaseDesc base;
    base.m_name = CorePbrMaterial::kShader;
    base.m_include = "Core_PBR/ShaderBase.hlsli";
    base.m_surfaceFields = {
        {"baseColor", MaterialParameterType::Float3, {0.5f, 0.5f, 0.5f}},
        {ShaderBaseDesc::kOpacityField, MaterialParameterType::Float, {1.0f}},
        {"normal", MaterialParameterType::Float3, {0.0f, 0.0f, 1.0f}},
        {"roughness", MaterialParameterType::Float, {0.5f}},
        {"metallic", MaterialParameterType::Float, {0.0f}},
        {"reflectance", MaterialParameterType::Float, {0.5f}},
        {"occlusion", MaterialParameterType::Float, {1.0f}},
        {"emission", MaterialParameterType::Float3, {}},
    };
    return base;
}

MaterialShaderDesc MakeCorePbrShader()
{
    using Material = CorePbrMaterial;
    MaterialShaderDesc shader;
    shader.m_name = Material::kShader;
    shader.m_shaderBase = Material::kShader;
    shader.m_shader = "Core_PBR/Core_PBR";
    const auto emission = [] {
        Metadata metadata = AsColor(Limit(
            Describe("Emissive", "Light that the surface emits, as a luminance. Multiplies the emissive texture.",
                     "Emission"),
            0.0, 1.0e6));
        metadata.emplace(PropertyMetadata::kSoftMin, 0.0);
        metadata.emplace(PropertyMetadata::kSoftMax, 10000.0);
        metadata.emplace(PropertyMetadata::kUnit, std::string("cd/m2"));
        return metadata;
    };
    shader.m_parameters = {
        {std::string(Material::kBaseColorFactor), MaterialParameterType::Float4, kOne,
         AsColor(Limit(Describe("Base Color", "Linear color and opacity. Multiplies the base color texture.", "Surface"),
                       0.0, 1.0))},
        {std::string(Material::kMetallicFactor), MaterialParameterType::Float, {1.0f},
         Limit(Describe("Metallic", "0 is a dielectric and 1 a metal. Multiplies the blue channel of its texture.",
                        "Surface"),
               0.0, 1.0)},
        {std::string(Material::kRoughnessFactor), MaterialParameterType::Float, {1.0f},
         Limit(Describe("Roughness", "Perceptual roughness: 0 is a mirror. Multiplies the green channel of its texture.",
                        "Surface"),
               0.0, 1.0)},
        {std::string(Material::kReflectance), MaterialParameterType::Float, {0.5f},
         Limit(Describe("Reflectance", "Reflection of a dielectric seen from the front: 0.5 is 4 %.", "Surface"), 0.0,
               1.0)},
        {std::string(Material::kNormalScale), MaterialParameterType::Float, {1.0f},
         Limit(Describe("Normal Strength", "Scales the X and Y of the normal map.", "Detail"), 0.0, 10.0)},
        {std::string(Material::kOcclusionStrength), MaterialParameterType::Float, {1.0f},
         Limit(Describe("Occlusion Strength", "How much the occlusion texture darkens the ambient light.", "Detail"),
               0.0, 1.0)},
        {std::string(Material::kEmissiveFactor), MaterialParameterType::Float3, {}, emission()},
    };
    shader.m_textures = {
        {std::string(Material::kBaseColorTexture), MaterialTextureUsage::Color, kOne,
         Describe("Base Color Map", "Color (sRGB) and opacity.", "Surface")},
        {std::string(Material::kMetallicRoughnessTexture), MaterialTextureUsage::Data, kOne,
         Describe("Metallic Roughness Map", "Roughness in green and metallic in blue.", "Surface")},
        {std::string(Material::kNormalTexture), MaterialTextureUsage::Normal, {0.5f, 0.5f, 1.0f, 1.0f},
         Describe("Normal Map", "Tangent space normals, +Y up.", "Detail")},
        {std::string(Material::kOcclusionTexture), MaterialTextureUsage::Data, kOne,
         Describe("Occlusion Map", "Ambient occlusion, in red.", "Detail")},
        {std::string(Material::kEmissiveTexture), MaterialTextureUsage::Color, kOne,
         Describe("Emissive Map", "Color of the emitted light.", "Emission")},
    };
    // Exactly the base color and the opacity of Core_PBR.hlsl.
    shader.m_rayColorFactor = Material::kBaseColorFactor;
    shader.m_rayColorTexture = Material::kBaseColorTexture;
    return shader;
}

} // namespace

void CoreMaterialShaders::Register(MaterialShaderRegistry& registry)
{
    registry.AddShaderBase(MakeCorePbrBase());
    registry.AddShader(MakeCorePbrShader());
}

} // namespace reality::core
