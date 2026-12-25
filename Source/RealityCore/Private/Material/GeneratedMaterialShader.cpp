#include <RealityCore/Material/GeneratedMaterialShader.h>

#include "MaterialCodeHash.h"

#include <RealityCore/Assets/AssetPath.h>
#include <RealityCore/Assets/MaterialView.h>
#include <RealityCore/Material/MaterialShaderRegistry.h>

#include <algorithm>
#include <cstddef>
#include <iterator>
#include <utility>

namespace reality::core
{

std::string GeneratedMaterialShader::MakePath(std::uint64_t codeHash)
{
    constexpr std::string_view kDigits = "0123456789abcdef";
    std::string text(16, '0');
    for (std::size_t i = text.size(); i > 0; --i, codeHash >>= 4)
    {
        text[i - 1] = kDigits[codeHash & 0xF];
    }
    return std::string(kPathPrefix) + text;
}

std::uint64_t GeneratedMaterialShader::HashCode(std::span<const MaterialEntryCode> entries) noexcept
{
    MaterialCodeHash hash;
    for (const MaterialEntryCode& entry : entries)
    {
        hash.Add(entry.m_entryPoint, entry.m_spirv);
    }
    return hash.Get();
}

bool GeneratedMaterialShader::IsGeneratedName(std::string_view shader) noexcept
{
    return shader.ends_with(".rmat") && AssetPath::IsValid(shader);
}

std::optional<GeneratedMaterialShader> GeneratedMaterialShader::Read(const MaterialView& material,
                                                                     const MaterialShaderRegistry& shaders,
                                                                     std::string& error)
{
    if (!material.HasProgram())
    {
        error = "the material has no program";
        return std::nullopt;
    }
    const MaterialProgramInfo& info = material.GetProgram();
    auto desc = std::make_shared<MaterialShaderDesc>();
    desc->m_name = material.GetShader();
    desc->m_shaderBase = material.GetString(info.m_shaderBase);
    desc->m_shader = MakePath(info.m_codeHash);
    desc->m_rayColorFactor = material.GetString(info.m_rayColorFactor);
    desc->m_rayColorTexture = material.GetString(info.m_rayColorTexture);
    for (const MaterialParameter& parameter : material.GetParameters())
    {
        MaterialParameterDesc value;
        value.m_name = material.GetString(parameter.m_name);
        value.m_type = parameter.m_type;
        std::copy(std::begin(parameter.m_value), std::end(parameter.m_value), value.m_defaultValue.begin());
        desc->m_parameters.push_back(std::move(value));
    }
    for (const MaterialProgramTexture& texture : material.GetProgramTextures())
    {
        MaterialTextureDesc value;
        value.m_name = material.GetString(texture.m_name);
        value.m_usage = static_cast<MaterialTextureUsage>(texture.m_usage);
        std::copy(std::begin(texture.m_defaultValue), std::end(texture.m_defaultValue), value.m_defaultValue.begin());
        desc->m_textures.push_back(std::move(value));
    }

    const ShaderBaseDesc* const base = shaders.FindShaderBase(desc->m_shaderBase);
    if (base == nullptr)
    {
        error = "the shader base \"" + desc->m_shaderBase + "\" is not registered";
        return std::nullopt;
    }
    if (!shaders.IsValid(*desc))
    {
        error = "the description of the program is not valid";
        return std::nullopt;
    }

    GeneratedMaterialShader result;
    bool found[3] = {};
    const std::span<const std::byte> code = material.GetProgramCode();
    for (const MaterialProgramEntry& entry : material.GetProgramEntries())
    {
        const std::span<const std::byte> spirv = code.subspan(static_cast<std::size_t>(entry.m_offset),
                                                              static_cast<std::size_t>(entry.m_size));
        found[static_cast<std::uint32_t>(entry.m_entryPoint) - 1] = true;
        result.m_entries.push_back({entry.m_entryPoint, {spirv.begin(), spirv.end()}});
    }
    if (!found[0] || !found[1] || (base->m_canBlend && !found[2]))
    {
        error = "the program lacks an entry point of its shader base";
        return std::nullopt;
    }
    result.m_desc = std::move(desc);
    return result;
}

} // namespace reality::core
