#include <RealityCore/NodeGraph/NodeType.h>

namespace reality::core
{
namespace
{

template <class Desc>
std::optional<std::uint32_t> FindByName(const std::vector<Desc>& descriptions, std::string_view name) noexcept
{
    for (std::size_t index = 0; index < descriptions.size(); ++index)
    {
        if (descriptions[index].m_name == name)
        {
            return static_cast<std::uint32_t>(index);
        }
    }
    return std::nullopt;
}

} // namespace

std::optional<std::uint32_t> NodeType::FindInput(std::string_view name) const noexcept
{
    return FindByName(m_inputs, name);
}

std::optional<std::uint32_t> NodeType::FindOutput(std::string_view name) const noexcept
{
    return FindByName(m_outputs, name);
}

std::optional<std::uint32_t> NodeType::FindProperty(std::string_view name) const noexcept
{
    return FindByName(m_properties, name);
}

} // namespace reality::core
