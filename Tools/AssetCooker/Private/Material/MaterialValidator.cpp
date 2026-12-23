#include <Material/MaterialValidator.h>

#include <algorithm>
#include <cstddef>
#include <string>
#include <string_view>

namespace reality::cooker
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

template <class Desc>
std::string Names(const std::vector<Desc>& descriptions)
{
    std::string names;
    for (const Desc& desc : descriptions)
    {
        names += (names.empty() ? "" : ", ") + desc.m_name;
    }
    return names.empty() ? "none" : names;
}

// "the shader X has no parameter Y (it has: ...)".
template <class Desc>
void ReportUnknown(const core::MaterialShaderDesc& shader, std::string_view kind, const std::string& name,
                   const std::vector<Desc>& descriptions, CookReport& report)
{
    report.AddError("the shader " + shader.m_name + " has no " + std::string(kind) + " \"" + name +
                    "\" (it has: " + Names(descriptions) + ")");
}

} // namespace

std::optional<std::vector<MaterialParameterValue>> MaterialValidator::Check(const SourceMaterial& material,
                                                                            const core::MaterialShaderDesc& shader,
                                                                            CookReport& report)
{
    bool isValid = true;
    std::vector<MaterialParameterValue> values;
    for (const SourceParameter& parameter : material.parameters)
    {
        const core::MaterialParameterDesc* const desc = Find(shader.m_parameters, parameter.name);
        if (desc == nullptr)
        {
            if (Find(shader.m_textures, parameter.name) != nullptr)
            {
                report.AddError("\"" + parameter.name + "\" is a texture: it goes in \"textures\"");
            }
            else
            {
                ReportUnknown(shader, "parameter", parameter.name, shader.m_parameters, report);
            }
            isValid = false;
            continue;
        }
        const auto count = static_cast<std::size_t>(desc->m_type);
        if (parameter.components.size() != count)
        {
            report.AddError("the parameter \"" + parameter.name + "\" of " + shader.m_name + " is " +
                            (count == 1 ? std::string("a number")
                                        : "an array of " + std::to_string(count) + " numbers") +
                            ", not " + std::to_string(parameter.components.size()));
            isValid = false;
            continue;
        }
        MaterialParameterValue value;
        value.name = parameter.name;
        value.type = desc->m_type;
        std::copy(parameter.components.begin(), parameter.components.end(), value.value.begin());
        values.push_back(std::move(value));
    }
    for (const SourceTexture& texture : material.textures)
    {
        if (Find(shader.m_textures, texture.name) == nullptr)
        {
            ReportUnknown(shader, "texture", texture.name, shader.m_textures, report);
            isValid = false;
        }
    }
    for (const MaterialOptionValue& option : material.options)
    {
        const core::MaterialOptionDesc* const desc = Find(shader.m_options, option.name);
        if (desc == nullptr)
        {
            ReportUnknown(shader, "option", option.name, shader.m_options, report);
            isValid = false;
        }
        else if (option.value >= desc->m_valueCount)
        {
            report.AddError("the option \"" + option.name + "\" goes from 0 to " +
                            std::to_string(desc->m_valueCount - 1));
            isValid = false;
        }
    }
    return isValid ? std::optional(std::move(values)) : std::nullopt;
}

} // namespace reality::cooker
