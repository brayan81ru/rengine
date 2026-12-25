#include <RealityCore/Material/CoreMaterialShaders.h>

#include <RealityCore/Formats/CorePbrMaterial.h>
#include <RealityCore/Material/MaterialShaderRegistry.h>

#include <array>
#include <string>

namespace reality::core
{
namespace
{

constexpr std::array<float, 4> kOne{1.0f, 1.0f, 1.0f, 1.0f};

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
    shader.m_parameters = {
        {std::string(Material::kBaseColorFactor), MaterialParameterType::Float4, kOne},
        {std::string(Material::kMetallicFactor), MaterialParameterType::Float, {1.0f}},
        {std::string(Material::kRoughnessFactor), MaterialParameterType::Float, {1.0f}},
        {std::string(Material::kReflectance), MaterialParameterType::Float, {0.5f}},
        {std::string(Material::kNormalScale), MaterialParameterType::Float, {1.0f}},
        {std::string(Material::kOcclusionStrength), MaterialParameterType::Float, {1.0f}},
        {std::string(Material::kEmissiveFactor), MaterialParameterType::Float3, {}},
    };
    shader.m_textures = {
        {std::string(Material::kBaseColorTexture), MaterialTextureUsage::Color, kOne},
        {std::string(Material::kMetallicRoughnessTexture), MaterialTextureUsage::Data, kOne},
        {std::string(Material::kNormalTexture), MaterialTextureUsage::Normal, {0.5f, 0.5f, 1.0f, 1.0f}},
        {std::string(Material::kOcclusionTexture), MaterialTextureUsage::Data, kOne},
        {std::string(Material::kEmissiveTexture), MaterialTextureUsage::Color, kOne},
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
