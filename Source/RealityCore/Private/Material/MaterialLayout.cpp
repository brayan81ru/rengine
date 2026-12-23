#include <RealityCore/Material/MaterialLayout.h>

#include <RealityCore/Assert/Assert.h>
#include <RealityCore/Material/MaterialShaderDesc.h>

namespace reality::core
{
namespace
{

constexpr std::uint32_t kComponentSize = 4;
constexpr std::uint32_t kTextureSize = 4;

} // namespace

MaterialLayout::MaterialLayout(const MaterialShaderDesc& desc)
    : m_textureCount(static_cast<std::uint32_t>(desc.m_textures.size()))
{
    std::uint32_t offset = kHeaderSize;
    m_parameterOffsets.reserve(desc.m_parameters.size());
    for (const MaterialParameterDesc& parameter : desc.m_parameters)
    {
        m_parameterOffsets.push_back(offset);
        // The value of the type is its number of components.
        offset += static_cast<std::uint32_t>(parameter.m_type) * kComponentSize;
    }
    m_firstTextureOffset = offset;
    offset += m_textureCount * kTextureSize;
    m_size = (offset + kBlockAlignment - 1) / kBlockAlignment * kBlockAlignment;
}

std::uint32_t MaterialLayout::GetParameterOffset(std::size_t index) const noexcept
{
    REALITY_ASSERT(index < m_parameterOffsets.size());
    return m_parameterOffsets[index];
}

std::uint32_t MaterialLayout::GetTextureOffset(std::size_t index) const noexcept
{
    REALITY_ASSERT(index < m_textureCount);
    return m_firstTextureOffset + static_cast<std::uint32_t>(index) * kTextureSize;
}

} // namespace reality::core
