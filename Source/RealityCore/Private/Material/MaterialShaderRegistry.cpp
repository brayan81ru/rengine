#include <RealityCore/Material/MaterialShaderRegistry.h>

#include <RealityCore/Assert/Assert.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <unordered_map>
#include <unordered_set>
#include <utility>

namespace reality::core
{
namespace
{

constexpr std::string_view kOptionPrefix = "MATERIAL_";

bool IsLetter(char character)
{
    return (character >= 'a' && character <= 'z') || (character >= 'A' && character <= 'Z') || character == '_';
}

bool IsIdentifier(std::string_view name)
{
    return !name.empty() && IsLetter(name.front()) &&
           std::ranges::all_of(name, [](char c) { return IsLetter(c) || (c >= '0' && c <= '9'); });
}

bool IsFinite(const std::array<float, 4>& value)
{
    return std::ranges::all_of(value, [](float component) { return std::isfinite(component); });
}

// Of a SurfaceFieldDesc or a MaterialParameterDesc, which have the same members.
template <class Desc>
bool IsValueValid(const Desc& desc)
{
    const auto count = static_cast<std::size_t>(desc.m_type);
    if (!IsIdentifier(desc.m_name) || count < 1 || count > desc.m_defaultValue.size() || !IsFinite(desc.m_defaultValue))
    {
        return false;
    }
    return std::all_of(desc.m_defaultValue.begin() + static_cast<std::ptrdiff_t>(count), desc.m_defaultValue.end(),
                       [](float component) { return component == 0.0f; });
}

bool IsBaseValid(const ShaderBaseDesc& desc)
{
    if (desc.m_name.empty() || desc.m_include.empty() || desc.m_vertexShader.empty() || desc.m_lightingShader.empty() ||
        (desc.m_canBlend && desc.m_forwardVertexShader.empty()) ||
        (desc.m_hasCustomData && desc.m_lightingShader == ShaderBaseDesc().m_lightingShader))
    {
        return false;
    }
    bool hasOpacity = false;
    std::unordered_set<std::string_view> names;
    for (const SurfaceFieldDesc& field : desc.m_surfaceFields)
    {
        if (!IsValueValid(field) || !names.insert(field.m_name).second)
        {
            return false;
        }
        hasOpacity = hasOpacity || (field.m_name == ShaderBaseDesc::kOpacityField &&
                                    field.m_type == MaterialParameterType::Float);
    }
    return hasOpacity;
}

} // namespace

// The descriptions are allocated one by one: their addresses never change.
struct MaterialShaderRegistry::Impl
{
    std::vector<std::unique_ptr<const ShaderBaseDesc>> m_bases; // In registration order.
    std::vector<std::unique_ptr<const MaterialShaderDesc>> m_shaders;
    std::unordered_map<std::string_view, const ShaderBaseDesc*> m_basesByName;
    std::unordered_map<std::string_view, const MaterialShaderDesc*> m_shadersByName;
    bool m_isFrozen = false;
};

MaterialShaderRegistry::MaterialShaderRegistry()
    : m_impl(std::make_unique<Impl>())
{
}

MaterialShaderRegistry::~MaterialShaderRegistry() = default;

bool MaterialShaderRegistry::AddShaderBase(ShaderBaseDesc desc)
{
    const bool isValid = !m_impl->m_isFrozen && IsBaseValid(desc) && !m_impl->m_basesByName.contains(desc.m_name);
    REALITY_ASSERT_MSG(isValid, "Invalid or repeated shader base, or the registry is frozen");
    if (isValid)
    {
        auto stored = std::make_unique<const ShaderBaseDesc>(std::move(desc));
        m_impl->m_basesByName.emplace(stored->m_name, stored.get());
        m_impl->m_bases.push_back(std::move(stored));
    }
    return isValid;
}

bool MaterialShaderRegistry::AddShader(MaterialShaderDesc desc)
{
    const bool isValid = !m_impl->m_isFrozen && IsValid(desc);
    REALITY_ASSERT_MSG(isValid, "Invalid or repeated material shader, or the registry is frozen");
    if (isValid)
    {
        auto stored = std::make_unique<const MaterialShaderDesc>(std::move(desc));
        m_impl->m_shadersByName.emplace(stored->m_name, stored.get());
        m_impl->m_shaders.push_back(std::move(stored));
    }
    return isValid;
}

bool MaterialShaderRegistry::IsValid(const MaterialShaderDesc& desc) const
{
    if (desc.m_name.empty() || desc.m_shader.empty() || FindShaderBase(desc.m_shaderBase) == nullptr ||
        FindShader(desc.m_name) != nullptr)
    {
        return false;
    }
    std::unordered_set<std::string_view> names; // Of parameters and textures, which are members of the same struct.
    for (const MaterialParameterDesc& parameter : desc.m_parameters)
    {
        if (!IsValueValid(parameter) || !names.insert(parameter.m_name).second)
        {
            return false;
        }
    }
    for (const MaterialTextureDesc& texture : desc.m_textures)
    {
        if (!IsIdentifier(texture.m_name) || !names.insert(texture.m_name).second ||
            !IsFinite(texture.m_defaultValue) || texture.m_usage > MaterialTextureUsage::Normal)
        {
            return false;
        }
    }
    if (!desc.m_rayColorFactor.empty()
        && std::ranges::none_of(desc.m_parameters, [&](const MaterialParameterDesc& parameter) {
               return parameter.m_name == desc.m_rayColorFactor && parameter.m_type == MaterialParameterType::Float4;
           }))
    {
        return false;
    }
    if (!desc.m_rayColorTexture.empty()
        && std::ranges::none_of(desc.m_textures, [&](const MaterialTextureDesc& texture) {
               return texture.m_name == desc.m_rayColorTexture;
           }))
    {
        return false;
    }
    std::uint64_t variants = 1;
    std::unordered_set<std::string_view> macros;
    for (const MaterialOptionDesc& option : desc.m_options)
    {
        if (!IsIdentifier(option.m_name) || !option.m_name.starts_with(kOptionPrefix) || option.m_valueCount < 2 ||
            option.m_defaultValue >= option.m_valueCount || !macros.insert(option.m_name).second)
        {
            return false;
        }
        variants *= option.m_valueCount;
        if (variants > MaterialShaderDesc::kMaxVariants)
        {
            return false;
        }
    }
    return true;
}

void MaterialShaderRegistry::Freeze() noexcept
{
    m_impl->m_isFrozen = true;
}

bool MaterialShaderRegistry::IsFrozen() const noexcept
{
    return m_impl->m_isFrozen;
}

const ShaderBaseDesc* MaterialShaderRegistry::FindShaderBase(std::string_view name) const noexcept
{
    const auto found = m_impl->m_basesByName.find(name);
    return found != m_impl->m_basesByName.end() ? found->second : nullptr;
}

const MaterialShaderDesc* MaterialShaderRegistry::FindShader(std::string_view name) const noexcept
{
    const auto found = m_impl->m_shadersByName.find(name);
    return found != m_impl->m_shadersByName.end() ? found->second : nullptr;
}

std::vector<const ShaderBaseDesc*> MaterialShaderRegistry::GetShaderBases() const
{
    std::vector<const ShaderBaseDesc*> bases;
    bases.reserve(m_impl->m_bases.size());
    for (const std::unique_ptr<const ShaderBaseDesc>& base : m_impl->m_bases)
    {
        bases.push_back(base.get());
    }
    return bases;
}

std::vector<const MaterialShaderDesc*> MaterialShaderRegistry::GetShaders() const
{
    std::vector<const MaterialShaderDesc*> shaders;
    shaders.reserve(m_impl->m_shaders.size());
    for (const std::unique_ptr<const MaterialShaderDesc>& shader : m_impl->m_shaders)
    {
        shaders.push_back(shader.get());
    }
    return shaders;
}

} // namespace reality::core
