#include <RealityEngine/Serialization/SceneFragment.h>

namespace reality::engine
{

std::size_t SceneFragment::GetByteSize() const noexcept
{
    std::size_t size = sizeof(SceneFragment) + m_data.m_entities.size() * sizeof(SceneEntityData)
        + m_places.size() * sizeof(FragmentPlace) + m_links.size() * sizeof(FragmentPrefabLink);
    for (const ComponentTableData& table : m_data.m_components)
    {
        size += sizeof(ComponentTableData) + table.m_type.size() + table.m_entities.size() * sizeof(std::uint32_t)
            + table.m_components.size();
    }
    for (const FragmentPrefabLink& link : m_links)
    {
        for (const PrefabOverrideData& change : link.m_unknownOverrides)
        {
            size += sizeof(PrefabOverrideData) + change.m_component.size() + change.m_property.size()
                + change.m_value.size();
        }
    }
    return size;
}

} // namespace reality::engine
