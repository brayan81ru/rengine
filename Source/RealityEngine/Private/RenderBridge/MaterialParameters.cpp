#include <RealityEngine/RenderBridge/MaterialParameters.h>

#include <RealityCore/Assert/Assert.h>
#include <RealityRenderer/Scene/MaterialParameterChange.h>

#include <algorithm>
#include <cmath>

namespace reality::engine
{

using core::MaterialParameterType;

MaterialParameters::MaterialParameters() = default;
MaterialParameters::~MaterialParameters() = default;

void MaterialParameters::Set(core::AssetId material, std::string_view name, float value)
{
    SetValue(material, name, MaterialParameterType::Float, {value, 0.0f, 0.0f, 0.0f});
}

void MaterialParameters::Set(core::AssetId material, std::string_view name, const glm::vec2& value)
{
    SetValue(material, name, MaterialParameterType::Float2, {value.x, value.y, 0.0f, 0.0f});
}

void MaterialParameters::Set(core::AssetId material, std::string_view name, const glm::vec3& value)
{
    SetValue(material, name, MaterialParameterType::Float3, {value.x, value.y, value.z, 0.0f});
}

void MaterialParameters::Set(core::AssetId material, std::string_view name, const glm::vec4& value)
{
    SetValue(material, name, MaterialParameterType::Float4, {value.x, value.y, value.z, value.w});
}

void MaterialParameters::SetValue(core::AssetId id, std::string_view name, MaterialParameterType type,
                                  const std::array<float, 4>& value)
{
    const bool isValid = id != core::AssetId{} && !name.empty()
        && std::ranges::all_of(value, [](float component) { return std::isfinite(component); });
    REALITY_ASSERT_MSG(isValid, "A material parameter needs a material, a name and finite values");
    if (!isValid)
    {
        return;
    }
    Material& material = m_materials[id.m_value];
    auto found = std::ranges::find(material.parameters, name, &Parameter::name);
    if (found == material.parameters.end())
    {
        material.parameters.push_back({std::string(name), type, value, State::Set});
    }
    else if (found->state != State::Reset && found->type == type && found->value == value)
    {
        return;
    }
    else
    {
        found->type = type;
        found->value = value;
        found->state = State::Set;
    }
    MarkPending(id, material);
}

void MaterialParameters::Reset(core::AssetId id, std::string_view name)
{
    const auto material = m_materials.find(id.m_value);
    if (material == m_materials.end())
    {
        return;
    }
    const auto found = std::ranges::find(material->second.parameters, name, &Parameter::name);
    if (found != material->second.parameters.end())
    {
        found->state = State::Reset;
        MarkPending(id, material->second);
    }
}

void MaterialParameters::Reset(core::AssetId id)
{
    const auto material = m_materials.find(id.m_value);
    if (material == m_materials.end())
    {
        return;
    }
    for (Parameter& parameter : material->second.parameters)
    {
        parameter.state = State::Reset;
    }
    MarkPending(id, material->second);
}

void MaterialParameters::MarkPending(core::AssetId id, Material& material)
{
    if (!material.isPending)
    {
        material.isPending = true;
        m_pending.push_back(id);
    }
}

void MaterialParameters::Resend(core::AssetId id)
{
    const auto material = m_materials.find(id.m_value);
    if (material == m_materials.end())
    {
        return;
    }
    for (Parameter& parameter : material->second.parameters)
    {
        if (parameter.state == State::Sent)
        {
            parameter.state = State::Set;
        }
    }
    MarkPending(id, material->second);
}

void MaterialParameters::TakeChanges(const std::function<bool(core::AssetId)>& isLoaded,
                                     std::vector<renderer::MaterialParameterChange>& changes)
{
    for (const core::AssetId id : m_pending)
    {
        const auto material = m_materials.find(id.m_value);
        REALITY_ASSERT(material != m_materials.end());
        std::vector<Parameter>& parameters = material->second.parameters;
        // If it is not loaded, Resend will send it all, and what was reset only has to be forgotten.
        if (isLoaded(id))
        {
            for (Parameter& parameter : parameters)
            {
                if (parameter.state != State::Sent)
                {
                    changes.push_back(
                        {id, parameter.name, parameter.type, parameter.value, parameter.state == State::Reset});
                }
                parameter.state = parameter.state == State::Reset ? State::Reset : State::Sent;
            }
        }
        std::erase_if(parameters, [](const Parameter& parameter) { return parameter.state == State::Reset; });
        material->second.isPending = false;
        if (parameters.empty())
        {
            m_materials.erase(material);
        }
    }
    m_pending.clear();
}

} // namespace reality::engine
