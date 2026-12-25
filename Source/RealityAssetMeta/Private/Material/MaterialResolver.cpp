#include <RealityAssetMeta/Material/MaterialResolver.h>

#include <RealityAssetMeta/Material/MaterialSource.h>

#include <RealityCore/Assert/Assert.h>
#include <RealityCore/Material/MaterialShaderRegistry.h>

#include <algorithm>
#include <cstddef>
#include <map>

namespace reality::assetmeta
{

namespace
{

template <class Desc>
const Desc* Find(const std::vector<Desc>& descriptions, std::string_view name)
{
    const auto found =
        std::find_if(descriptions.begin(), descriptions.end(), [name](const Desc& desc) { return desc.m_name == name; });
    return found != descriptions.end() ? &*found : nullptr;
}

// "the shader X has no parameter Y (it has: ...)".
template <class Desc>
std::string Unknown(const core::MaterialShaderDesc& shader, std::string_view kind, const std::string& name,
                    const std::vector<Desc>& descriptions)
{
    std::string names;
    for (const Desc& desc : descriptions)
    {
        names += (names.empty() ? "" : ", ") + desc.m_name;
    }
    return "the shader " + shader.m_name + " has no " + std::string(kind) + " \"" + name +
           "\" (it has: " + (names.empty() ? "none" : names) + ")";
}

// Those of the map, which is sorted by name.
template <class T>
std::vector<T> Values(std::map<std::string, T>& map)
{
    std::vector<T> values;
    values.reserve(map.size());
    for (auto& [name, value] : map)
    {
        values.push_back(std::move(value));
    }
    return values;
}

} // namespace

std::optional<MaterialDescription> MaterialResolver::Resolve(const MaterialSource& source,
                                                             const std::optional<Parent>& parent,
                                                             const core::MaterialShaderRegistry& shaders,
                                                             const FindTexture& findTexture,
                                                             std::vector<std::string>& errors)
{
    const std::string& shaderName = parent && parent->m_description != nullptr ? parent->m_description->m_shader
                                                                               : source.m_shader;
    const core::MaterialShaderDesc* const shader = shaders.FindShader(shaderName);
    if (shader == nullptr)
    {
        errors.push_back("there is no material shader \"" + shaderName + "\"");
        return std::nullopt;
    }

    const bool cannotBlend = !source.m_isInstance && source.m_blendMode == core::MaterialBlendMode::Blend &&
                             !shaders.FindShaderBase(shader->m_shaderBase)->m_canBlend;
    if (cannotBlend)
    {
        errors.push_back("the shader " + shader->m_name + " cannot blend");
    }
    std::optional<MaterialDescription> description = Resolve(source, parent, *shader, findTexture, errors);
    return cannotBlend ? std::nullopt : description;
}

std::optional<MaterialDescription> MaterialResolver::Resolve(const MaterialSource& source,
                                                             const std::optional<Parent>& parent,
                                                             const core::MaterialShaderDesc& shader,
                                                             const FindTexture& findTexture,
                                                             std::vector<std::string>& errors)
{
    REALITY_ASSERT_MSG(source.m_isInstance == parent.has_value(), "an instance, and only it, has a parent");
    const MaterialDescription* const base = parent ? parent->m_description : nullptr;
    REALITY_ASSERT_MSG(!parent || base != nullptr, "the parent has no description");
    if (source.m_isInstance != (base != nullptr))
    {
        errors.push_back("an instance, and only an instance, needs its parent");
        return std::nullopt;
    }
    const std::size_t previous = errors.size();

    std::map<std::string, MaterialDescription::Parameter> parameters;
    std::map<std::string, MaterialDescription::Texture> textures;
    std::map<std::string, MaterialSourceOption> options;
    // An instance only says what it replaces of its master: the values of a master stay there.
    if (base != nullptr && base->m_parent != core::AssetId{})
    {
        for (const auto& value : base->m_parameters)
        {
            parameters.emplace(value.m_name, value);
        }
        for (const auto& texture : base->m_textures)
        {
            textures.emplace(texture.m_name, texture);
        }
    }

    for (const MaterialSourceParameter& parameter : source.m_parameters)
    {
        const core::MaterialParameterDesc* const desc = Find(shader.m_parameters, parameter.m_name);
        if (desc == nullptr)
        {
            errors.push_back(Find(shader.m_textures, parameter.m_name) != nullptr
                                 ? "\"" + parameter.m_name + "\" is a texture: it goes in \"textures\""
                                 : Unknown(shader, "parameter", parameter.m_name, shader.m_parameters));
            continue;
        }
        const auto count = static_cast<std::size_t>(desc->m_type);
        if (parameter.m_count != count)
        {
            errors.push_back("the parameter \"" + parameter.m_name + "\" of " + shader.m_name + " is " +
                             (count == 1 ? std::string("a number")
                                         : "an array of " + std::to_string(count) + " numbers") +
                             ", not " + std::to_string(parameter.m_count));
            continue;
        }
        parameters.insert_or_assign(parameter.m_name,
                                    MaterialDescription::Parameter{parameter.m_name, desc->m_type, parameter.m_value});
    }

    for (const MaterialSourceTexture& texture : source.m_textures)
    {
        const core::MaterialTextureDesc* const desc = Find(shader.m_textures, texture.m_name);
        if (desc == nullptr)
        {
            errors.push_back(Unknown(shader, "texture", texture.m_name, shader.m_textures));
            continue;
        }
        const std::optional<core::AssetId> id = findTexture(texture.m_path, desc->m_usage);
        if (!id)
        {
            errors.push_back("the texture \"" + texture.m_name + "\" cannot use \"" + texture.m_path + "\"");
            continue;
        }
        textures.insert_or_assign(texture.m_name, MaterialDescription::Texture{texture.m_name, *id, texture.m_addressU,
                                                                               texture.m_addressV, texture.m_filter,
                                                                               texture.m_texCoordSet});
    }

    for (const MaterialSourceOption& option : source.m_options)
    {
        const core::MaterialOptionDesc* const desc = Find(shader.m_options, option.m_name);
        if (desc == nullptr)
        {
            errors.push_back(Unknown(shader, "option", option.m_name, shader.m_options));
        }
        else if (option.m_value >= desc->m_valueCount)
        {
            errors.push_back("the option \"" + option.m_name + "\" goes from 0 to " +
                             std::to_string(desc->m_valueCount - 1));
        }
        else
        {
            options.insert_or_assign(option.m_name, option);
        }
    }

    const core::MaterialBlendMode blendMode = base != nullptr ? base->m_blendMode : source.m_blendMode;
    if (source.m_alphaCutoff && blendMode != core::MaterialBlendMode::Masked)
    {
        errors.push_back(base == nullptr ? "\"alphaCutoff\" is only for the blend mode \"masked\""
                                         : "\"alphaCutoff\" is only for a master of blend mode \"masked\"");
    }
    if (errors.size() != previous)
    {
        return std::nullopt;
    }

    MaterialDescription description;
    description.m_shader = shader.m_name;
    description.m_blendMode = blendMode;
    description.m_twoSided = base != nullptr ? base->m_twoSided : source.m_twoSided;
    description.m_alphaCutoff = source.m_alphaCutoff.value_or(base != nullptr ? base->m_alphaCutoff
                                                                              : description.m_alphaCutoff);
    if (base != nullptr)
    {
        // Chains are flat: always the master.
        description.m_parent = base->m_parent != core::AssetId{} ? base->m_parent : parent->m_id;
    }
    description.m_parameters = Values(parameters);
    description.m_textures = Values(textures);
    description.m_options = Values(options);
    return description;
}

} // namespace reality::assetmeta
