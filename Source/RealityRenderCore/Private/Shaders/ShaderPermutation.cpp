#include <RealityRenderCore/Shaders/ShaderPermutation.h>

#include <RealityCore/Assert/Assert.h>

#include <algorithm>

namespace reality::rendercore
{

namespace
{

constexpr bool IsLetter(char c) noexcept
{
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_';
}

[[maybe_unused]] bool IsIdentifier(std::string_view name) noexcept
{
    return !name.empty() && IsLetter(name.front()) &&
           std::ranges::all_of(name, [](char c) { return IsLetter(c) || (c >= '0' && c <= '9'); });
}

} // namespace

ShaderPermutation& ShaderPermutation::Set(std::string_view name, std::uint32_t value)
{
    REALITY_ASSERT_MSG(IsIdentifier(name), "The name of a shader macro must be an HLSL identifier");
    const auto at = std::ranges::lower_bound(m_defines, name, {}, &ShaderDefine::name);
    if (at != m_defines.end() && at->name == name)
    {
        at->value = value;
    }
    else
    {
        m_defines.insert(at, ShaderDefine{std::string(name), value});
    }
    return *this;
}

std::string ShaderPermutation::ToString() const
{
    std::string text;
    for (const ShaderDefine& define : m_defines)
    {
        if (!text.empty())
        {
            text += '.';
        }
        text += define.name;
        text += '-';
        text += std::to_string(define.value);
    }
    return text;
}

} // namespace reality::rendercore
