#include "TestMaterialShaders.h"

#include <RealityCore/Formats/CorePbrMaterial.h>
#include <RealityCore/Material/MaterialShaderRegistry.h>

#include <doctest/doctest.h>

using namespace reality::core;

ShaderBaseDesc TestMaterialShaders::MakeFlatBase()
{
    ShaderBaseDesc base;
    base.m_name = kFlat;
    base.m_include = "Test/Flat/ShaderBase.hlsli";
    base.m_surfaceFields = {{"color", MaterialParameterType::Float3, {1.0f, 0.0f, 1.0f}},
                            {ShaderBaseDesc::kOpacityField, MaterialParameterType::Float, {1.0f}}};
    base.m_lightingShader = "Test/Flat/Lighting";
    base.m_canBlend = false;
    return base;
}

MaterialShaderDesc TestMaterialShaders::MakeFlat()
{
    MaterialShaderDesc shader;
    shader.m_name = kFlat;
    shader.m_shaderBase = kFlat;
    shader.m_shader = "Test/Flat/Flat";
    shader.m_parameters = {{"Color", MaterialParameterType::Float3, {1.0f, 1.0f, 1.0f}},
                           {"Opacity", MaterialParameterType::Float, {1.0f}}};
    return shader;
}

MaterialShaderDesc TestMaterialShaders::MakeStripes()
{
    MaterialShaderDesc shader;
    shader.m_name = kStripes;
    shader.m_shaderBase = CorePbrMaterial::kShader;
    shader.m_shader = "Test/Stripes/Stripes";
    shader.m_parameters = {{"Emission", MaterialParameterType::Float3, {1.0f, 1.0f, 1.0f}},
                           {"Opacity", MaterialParameterType::Float, {1.0f}},
                           {"StripeCount", MaterialParameterType::Float, {2.0f}}};
    shader.m_textures = {{"Mask", MaterialTextureUsage::Color, {1.0f, 1.0f, 1.0f, 1.0f}}};
    shader.m_options = {{"MATERIAL_STRIPES", 2, 1}};
    return shader;
}

void TestMaterialShaders::Register(MaterialShaderRegistry& registry)
{
    MaterialShaderDesc plain = MakeStripes();
    plain.m_name = kPlain;
    plain.m_options[0].m_defaultValue = 0;
    REQUIRE(registry.AddShaderBase(MakeFlatBase()));
    REQUIRE(registry.AddShader(MakeFlat()));
    REQUIRE(registry.AddShader(MakeStripes()));
    REQUIRE(registry.AddShader(plain));
}
