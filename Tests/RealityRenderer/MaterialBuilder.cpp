#include "MaterialBuilder.h"

#include <algorithm>

using namespace reality::core;

MaterialBuilder::MaterialBuilder(std::string_view shader)
{
    m_material.strings.clear();
    m_material.parameters.clear();
    m_material.textures.clear();
    m_material.info = MaterialInfo{};
    m_material.info.m_shader = Append(shader);
}

MaterialBuilder& MaterialBuilder::Blend(MaterialBlendMode mode)
{
    m_material.info.m_blendMode = mode;
    return *this;
}

MaterialBuilder& MaterialBuilder::TwoSided()
{
    m_material.info.m_flags = MaterialInfo::kFlagTwoSided;
    return *this;
}

MaterialBuilder& MaterialBuilder::Parameter(std::string_view name, std::initializer_list<float> values)
{
    MaterialParameter parameter;
    parameter.m_name = Append(name);
    parameter.m_type = static_cast<MaterialParameterType>(values.size());
    std::copy(values.begin(), values.end(), parameter.m_value);
    m_material.parameters.push_back(parameter);
    return *this;
}

MaterialBuilder& MaterialBuilder::Texture(std::string_view name, AssetId texture, MaterialFilter filter,
                                          std::uint8_t texCoordSet)
{
    MaterialTexture reference;
    reference.m_texture = texture;
    reference.m_name = Append(name);
    reference.m_filter = filter;
    reference.m_texCoordSet = texCoordSet;
    m_material.textures.push_back(reference);
    return *this;
}

MaterialBuilder& MaterialBuilder::Address(MaterialAddressMode u, MaterialAddressMode v)
{
    m_material.textures.back().m_addressU = u;
    m_material.textures.back().m_addressV = v;
    return *this;
}

MaterialBuilder& MaterialBuilder::Option(std::string_view name, std::uint32_t value)
{
    m_material.options.push_back({Append(name), value});
    return *this;
}

MaterialBuilder& MaterialBuilder::AlphaCutoff(float value)
{
    m_material.info.m_alphaCutoff = value;
    return *this;
}

MaterialBuilder& MaterialBuilder::Parent(AssetId master)
{
    m_material.parent = master;
    return *this;
}

FileString MaterialBuilder::Append(std::string_view text)
{
    const FileString result{static_cast<std::uint32_t>(m_material.strings.size()),
                            static_cast<std::uint32_t>(text.size())};
    m_material.strings += text;
    return result;
}
