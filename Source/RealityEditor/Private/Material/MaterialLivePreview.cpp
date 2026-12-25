#include <RealityEditor/Material/MaterialLivePreview.h>

#include <RealityAssetMeta/Material/MaterialWriter.h>
#include <RealityCore/Math/Glm.h>
#include <RealityEngine/RenderBridge/MaterialParameters.h>
#include <RealityEngine/RenderBridge/SceneExtractor.h>

#include <algorithm>

namespace reality::editor
{
namespace
{

using assetmeta::MaterialDescription;

const MaterialDescription::Parameter* Find(const MaterialDescription& material, const std::string& name) noexcept
{
    const auto found = std::ranges::find_if(
        material.m_parameters, [&name](const MaterialDescription::Parameter& p) { return p.m_name == name; });
    return found == material.m_parameters.end() ? nullptr : &*found;
}

// Whether to is from with other values of parameters, or with more of them.
bool OnlyValues(const MaterialDescription& from, const MaterialDescription& to) noexcept
{
    return from.m_shader == to.m_shader && from.m_blendMode == to.m_blendMode && from.m_twoSided == to.m_twoSided
        && from.m_alphaCutoff == to.m_alphaCutoff && from.m_parent == to.m_parent && from.m_textures == to.m_textures
        && from.m_options == to.m_options
        && std::ranges::all_of(from.m_parameters, [&to](const MaterialDescription::Parameter& parameter) {
               const auto* const next = Find(to, parameter.m_name);
               return next != nullptr && next->m_type == parameter.m_type;
           });
}

void Set(engine::MaterialParameters& parameters, core::AssetId material,
         const MaterialDescription::Parameter& value)
{
    const auto& v = value.m_value;
    switch (value.m_type)
    {
    case core::MaterialParameterType::Float: parameters.Set(material, value.m_name, v[0]); break;
    case core::MaterialParameterType::Float2: parameters.Set(material, value.m_name, glm::vec2(v[0], v[1])); break;
    case core::MaterialParameterType::Float3:
        parameters.Set(material, value.m_name, glm::vec3(v[0], v[1], v[2]));
        break;
    case core::MaterialParameterType::Float4:
        parameters.Set(material, value.m_name, glm::vec4(v[0], v[1], v[2], v[3]));
        break;
    }
}

} // namespace

MaterialLivePreview::MaterialLivePreview(engine::SceneExtractor& extractor, core::AssetId material) noexcept
    : m_extractor(extractor)
    , m_material(material)
{
}

MaterialLivePreview::~MaterialLivePreview()
{
    Stop();
}

void MaterialLivePreview::Show(const MaterialDescription& material, const core::GeneratedMaterialShader* shader)
{
    const auto pathOf = [](const core::GeneratedMaterialShader* program) {
        return program != nullptr ? std::string_view(program->m_desc->m_shader) : std::string_view();
    };
    const bool isSameShader = pathOf(shader) == pathOf(m_shader ? &*m_shader : nullptr);
    if (m_shown && isSameShader && *m_shown == material)
    {
        return;
    }
    engine::MaterialParameters& parameters = m_extractor.GetMaterialParameters();
    if (m_shown && isSameShader && OnlyValues(*m_shown, material))
    {
        for (const MaterialDescription::Parameter& value : material.m_parameters)
        {
            const auto* const before = Find(*m_shown, value.m_name);
            if (before == nullptr || !(*before == value))
            {
                Set(parameters, m_material, value);
            }
        }
        m_shown = material;
        return;
    }
    if (m_extractor.SetMaterialDraft(m_material, assetmeta::MaterialWriter::Write(material, shader)))
    {
        m_shader = shader != nullptr ? std::optional<core::GeneratedMaterialShader>(*shader) : std::nullopt;
        parameters.Reset(m_material); // The draft has them all.
        m_shown = material;
    }
}

void MaterialLivePreview::Commit()
{
    if (m_shown
        && m_extractor.SetMaterialDraft(
            m_material, assetmeta::MaterialWriter::Write(*m_shown, m_shader ? &*m_shader : nullptr)))
    {
        m_extractor.GetMaterialParameters().Reset(m_material);
    }
}

void MaterialLivePreview::Stop()
{
    if (!m_shown)
    {
        return;
    }
    m_shown.reset();
    m_shader.reset();
    m_extractor.ClearMaterialDraft(m_material);
    m_extractor.GetMaterialParameters().Reset(m_material);
}

} // namespace reality::editor
