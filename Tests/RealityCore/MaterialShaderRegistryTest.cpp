#include <RealityCore/Formats/CorePbrMaterial.h>
#include <RealityCore/Material/CoreMaterialShaders.h>
#include <RealityCore/Material/MaterialLayout.h>
#include <RealityCore/Material/MaterialShaderRegistry.h>
#include <RealityCore/Reflection/PropertyMetadata.h>

#include "ScopedAssertRecorder.h"

#include <doctest/doctest.h>

#include <limits>
#include <string>

using namespace reality::core;

namespace
{

ShaderBaseDesc MakeBase(std::string name = "Base")
{
    ShaderBaseDesc base;
    base.m_name = std::move(name);
    base.m_include = "Test/Base.hlsli";
    base.m_surfaceFields = {{"opacity", MaterialParameterType::Float, {1.0f}},
                            {"color", MaterialParameterType::Float3, {}}};
    return base;
}

MaterialShaderDesc MakeShader(std::string name = "Shader")
{
    MaterialShaderDesc shader;
    shader.m_name = std::move(name);
    shader.m_shaderBase = "Base";
    shader.m_shader = "Test/Shader";
    shader.m_parameters = {{"Tint", MaterialParameterType::Float2, {0.5f, 1.0f}}};
    shader.m_textures = {{"Mask", MaterialTextureUsage::Data, {}}};
    shader.m_options = {{"MATERIAL_FAST", 2, 1}};
    return shader;
}

} // namespace

TEST_CASE("MaterialShaderRegistry: what is added is found, in order and without moving")
{
    MaterialShaderRegistry registry;
    CHECK(registry.AddShaderBase(MakeBase()));
    CHECK(registry.AddShader(MakeShader()));
    const ShaderBaseDesc* const base = registry.FindShaderBase("Base");
    const MaterialShaderDesc* const shader = registry.FindShader("Shader");
    REQUIRE(base != nullptr);
    REQUIRE(shader != nullptr);
    CHECK(shader->m_parameters[0].m_name == "Tint");
    for (int i = 0; i < 50; ++i)
    {
        CHECK(registry.AddShaderBase(MakeBase("Base" + std::to_string(i))));
        CHECK(registry.AddShader(MakeShader("Shader" + std::to_string(i))));
    }
    CHECK(registry.FindShaderBase("Base") == base);
    CHECK(registry.FindShader("Shader") == shader);
    CHECK(registry.FindShader("Other") == nullptr);
    CHECK(registry.FindShaderBase("Other") == nullptr);
    REQUIRE(registry.GetShaders().size() == 51);
    REQUIRE(registry.GetShaderBases().size() == 51);
    CHECK(registry.GetShaders()[0] == shader);
    CHECK(registry.GetShaders()[50]->m_name == "Shader49");
    CHECK(registry.GetShaderBases()[0] == base);
    CHECK(registry.GetShaderBases()[50]->m_name == "Base49");
}

TEST_CASE("MaterialShaderRegistry: nothing is added after Freeze")
{
    MaterialShaderRegistry registry;
    CHECK(registry.AddShaderBase(MakeBase()));
    CHECK_FALSE(registry.IsFrozen());
    registry.Freeze();
    CHECK(registry.IsFrozen());
    CHECK(registry.IsValid(MakeShader())); // The one of a file.
    const ScopedAssertRecorder recorder;
    CHECK_FALSE(registry.AddShaderBase(MakeBase("Other")));
    CHECK_FALSE(registry.AddShader(MakeShader()));
    CHECK(recorder.GetCount() == 2);
    CHECK(registry.FindShader("Shader") == nullptr);
}

TEST_CASE("MaterialShaderRegistry: bases that break a rule are not registered")
{
    const ScopedAssertRecorder recorder;
    MaterialShaderRegistry registry;
    CHECK(registry.AddShaderBase(MakeBase()));
    CHECK_FALSE(registry.AddShaderBase(MakeBase()));
    CHECK_FALSE(registry.AddShaderBase(MakeBase("")));

    const auto isRejected = [&registry](auto change) {
        ShaderBaseDesc base = MakeBase("Changed");
        change(base);
        return !registry.AddShaderBase(std::move(base));
    };
    CHECK(isRejected([](ShaderBaseDesc& base) { base.m_include.clear(); }));
    CHECK(isRejected([](ShaderBaseDesc& base) { base.m_vertexShader.clear(); }));
    CHECK(isRejected([](ShaderBaseDesc& base) { base.m_lightingShader.clear(); }));
    CHECK(isRejected([](ShaderBaseDesc& base) { base.m_forwardVertexShader.clear(); }));
    CHECK(isRejected([](ShaderBaseDesc& base) { base.m_hasCustomData = true; })); // With the standard lighting.
    CHECK(isRejected([](ShaderBaseDesc& base) { base.m_surfaceFields.clear(); })); // Without opacity.
    CHECK(isRejected([](ShaderBaseDesc& base) { base.m_surfaceFields[0].m_type = MaterialParameterType::Float2; }));
    CHECK(isRejected([](ShaderBaseDesc& base) { base.m_surfaceFields[1].m_name = "opacity"; }));
    CHECK(isRejected([](ShaderBaseDesc& base) { base.m_surfaceFields[1].m_name = "2nd"; }));
    CHECK(isRejected([](ShaderBaseDesc& base) { base.m_surfaceFields[1].m_defaultValue[3] = 1.0f; }));
    CHECK(registry.GetShaderBases().size() == 1);

    ShaderBaseDesc valid = MakeBase("Changed");
    valid.m_canBlend = false;
    valid.m_forwardVertexShader.clear();
    valid.m_hasCustomData = true;
    valid.m_lightingShader = "Test/Lighting";
    CHECK(registry.AddShaderBase(std::move(valid)));
}

TEST_CASE("MaterialShaderRegistry: shaders that break a rule are not valid")
{
    MaterialShaderRegistry registry;
    CHECK(registry.AddShaderBase(MakeBase()));
    CHECK(registry.AddShader(MakeShader("Existing")));
    CHECK(registry.IsValid(MakeShader()));
    CHECK_FALSE(registry.IsValid(MakeShader("Existing")));
    CHECK_FALSE(registry.IsValid(MakeShader("")));

    const auto isValid = [&registry](auto change) {
        MaterialShaderDesc shader = MakeShader();
        change(shader);
        return registry.IsValid(shader);
    };
    CHECK_FALSE(isValid([](MaterialShaderDesc& shader) { shader.m_shaderBase = "Other"; }));
    CHECK_FALSE(isValid([](MaterialShaderDesc& shader) { shader.m_shader.clear(); }));
    for (const char* const name : {"", "1st", "a b", "a-b", "a;b", "\xC3\xB1"})
    {
        CAPTURE(name);
        CHECK_FALSE(isValid([name](MaterialShaderDesc& shader) { shader.m_parameters[0].m_name = name; }));
        CHECK_FALSE(isValid([name](MaterialShaderDesc& shader) { shader.m_textures[0].m_name = name; }));
    }
    CHECK(isValid([](MaterialShaderDesc& shader) { shader.m_parameters[0].m_name = "_a1"; }));
    CHECK_FALSE(isValid([](MaterialShaderDesc& shader) { shader.m_textures[0].m_name = "Tint"; })); // Of a parameter.
    CHECK_FALSE(isValid([](MaterialShaderDesc& shader) { shader.m_parameters.push_back(shader.m_parameters[0]); }));
    CHECK_FALSE(isValid([](MaterialShaderDesc& shader) { shader.m_parameters[0].m_type = MaterialParameterType{0}; }));
    CHECK_FALSE(isValid([](MaterialShaderDesc& shader) { shader.m_parameters[0].m_type = MaterialParameterType{5}; }));
    CHECK_FALSE(isValid([](MaterialShaderDesc& shader) { shader.m_parameters[0].m_defaultValue[2] = 1.0f; }));
    constexpr float kNan = std::numeric_limits<float>::quiet_NaN();
    CHECK_FALSE(isValid([](MaterialShaderDesc& shader) { shader.m_parameters[0].m_defaultValue[0] = kNan; }));
    CHECK_FALSE(isValid([](MaterialShaderDesc& shader) { shader.m_textures[0].m_defaultValue[3] = kNan; }));
    CHECK_FALSE(isValid([](MaterialShaderDesc& shader) { shader.m_textures[0].m_usage = MaterialTextureUsage{3}; }));

    // What the rays see: a Float4 and a texture, of the shader.
    const auto isRayColorValid = [&isValid](const char* factor, const char* texture) {
        return isValid([=](MaterialShaderDesc& shader) {
            shader.m_parameters.push_back({"Color", MaterialParameterType::Float4, {}});
            shader.m_rayColorFactor = factor;
            shader.m_rayColorTexture = texture;
        });
    };
    CHECK(isRayColorValid("Color", "Mask"));
    CHECK(isRayColorValid("Color", ""));
    CHECK(isRayColorValid("", "Mask"));
    CHECK_FALSE(isRayColorValid("Tint", "")); // A Float2.
    CHECK_FALSE(isRayColorValid("Mask", ""));
    CHECK_FALSE(isRayColorValid("Other", ""));
    CHECK_FALSE(isRayColorValid("", "Color"));
    CHECK_FALSE(isRayColorValid("", "Other"));

    CHECK_FALSE(isValid([](MaterialShaderDesc& shader) { shader.m_options[0].m_name = "FAST"; }));
    CHECK_FALSE(isValid([](MaterialShaderDesc& shader) { shader.m_options[0].m_name = "MATERIAL_A=1"; }));
    CHECK_FALSE(isValid([](MaterialShaderDesc& shader) { shader.m_options[0].m_valueCount = 1; }));
    CHECK_FALSE(isValid([](MaterialShaderDesc& shader) { shader.m_options[0].m_defaultValue = 2; }));
    CHECK_FALSE(isValid([](MaterialShaderDesc& shader) { shader.m_options.push_back(shader.m_options[0]); }));
    CHECK(isValid([](MaterialShaderDesc& shader) { shader.m_options.push_back({"MATERIAL_MORE", 32, 0}); })); // 64.
    CHECK_FALSE(isValid([](MaterialShaderDesc& shader) { shader.m_options.push_back({"MATERIAL_MORE", 33, 0}); }));
    CHECK_FALSE(isValid([](MaterialShaderDesc& shader) { shader.m_options.push_back({"MATERIAL_MORE", ~0u, 0}); }));

    const ScopedAssertRecorder recorder;
    CHECK_FALSE(registry.AddShader(MakeShader("Existing")));
    CHECK(recorder.GetCount() == 1);
}

TEST_CASE("CoreMaterialShaders: Core_PBR has the values of glTF and the reflectance of Filament")
{
    MaterialShaderRegistry registry;
    CoreMaterialShaders::Register(registry);
    const MaterialShaderDesc* const shader = registry.FindShader(CorePbrMaterial::kShader);
    REQUIRE(shader != nullptr);
    REQUIRE(registry.FindShaderBase(shader->m_shaderBase) != nullptr);
    CHECK(registry.FindShaderBase(shader->m_shaderBase)->m_canBlend);
    CHECK(shader->m_parameters.size() == 7);
    CHECK(shader->m_textures.size() == 5);
    CHECK(shader->m_options.empty());
    CHECK(MaterialLayout(*shader).GetSize() == 96);
    CHECK((shader->m_rayColorFactor == CorePbrMaterial::kBaseColorFactor));
    CHECK((shader->m_rayColorTexture == CorePbrMaterial::kBaseColorTexture));
}

TEST_CASE("Every parameter and texture of Core_PBR has what a tool shows")
{
    MaterialShaderRegistry registry;
    CoreMaterialShaders::Register(registry);
    const MaterialShaderDesc* const shader = registry.FindShader(CorePbrMaterial::kShader);
    REQUIRE(shader != nullptr);
    const auto checkNames = [](const Metadata& metadata) {
        CHECK(metadata.contains(PropertyMetadata::kDisplayName));
        CHECK(metadata.contains(PropertyMetadata::kTooltip));
        CHECK(metadata.contains(PropertyMetadata::kCategory));
    };
    for (const MaterialParameterDesc& parameter : shader->m_parameters)
    {
        CAPTURE(parameter.m_name);
        checkNames(parameter.m_metadata);
        CHECK(parameter.m_metadata.contains(PropertyMetadata::kMin));
        CHECK(parameter.m_metadata.contains(PropertyMetadata::kMax));
    }
    for (const MaterialTextureDesc& texture : shader->m_textures)
    {
        CAPTURE(texture.m_name);
        checkNames(texture.m_metadata);
    }
}
