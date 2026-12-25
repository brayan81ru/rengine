#include <RealityEngine/Transform/TagComponent.h>

#include <RealityCore/Reflection/TypeBuilder.h>

#include <algorithm>

namespace reality::engine
{

bool TagComponent::Add(Tag tag)
{
    const auto position = std::ranges::lower_bound(m_tags, tag);
    if (position != m_tags.end() && *position == tag)
    {
        return false;
    }
    m_tags.insert(position, tag);
    return true;
}

bool TagComponent::Remove(Tag tag)
{
    const auto position = std::ranges::lower_bound(m_tags, tag);
    if (position == m_tags.end() || *position != tag)
    {
        return false;
    }
    m_tags.erase(position);
    return true;
}

bool TagComponent::Has(Tag tag) const noexcept
{
    return std::ranges::binary_search(m_tags, tag);
}

void TagComponent::RegisterType(core::TypeRegistry& registry)
{
    core::TypeBuilder<TagComponent>(registry, "TagComponent")
        .Meta("DisplayName", "Tags")
        .Meta("Tooltip", "Labels for the logic of the game.")
        .Meta("Category", "General")
        .Property<&TagComponent::m_tags>("Tags",
            {{"DisplayName", "Tags"}, {"Tooltip", "Labels of the entity, without repetitions."}});
}

} // namespace reality::engine
