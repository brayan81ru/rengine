#include <RealityEngine/Serialization/ComponentRegistry.h>

#include <algorithm>

namespace reality::engine
{

const ComponentType* ComponentRegistry::Find(std::string_view name) const noexcept
{
    const auto found = std::ranges::lower_bound(m_types, name, {}, &ComponentType::m_name);
    return found != m_types.end() && found->m_name == name ? &*found : nullptr;
}

void ComponentRegistry::Add(const ComponentType& component)
{
    const auto position = std::ranges::lower_bound(m_types, component.m_name, {}, &ComponentType::m_name);
    const bool isNew = position == m_types.end() || position->m_name != component.m_name;
    REALITY_ASSERT_MSG(isNew, "The component is already registered");
    if (isNew)
    {
        m_types.insert(position, component);
    }
}

} // namespace reality::engine
