#include <RealityEditor/Inspector/InspectorRegistry.h>

#include <RealityCore/Assert/Assert.h>
#include <RealityCore/Reflection/TypeInfo.h>
#include <RealityEditor/Inspector/IComponentInspector.h>
#include <RealityEditor/Inspector/IPropertyDrawer.h>
#include <RealityEditor/Properties/PropertyDescription.h>

#include <utility>
#include <variant>

namespace reality::editor
{

InspectorRegistry::InspectorRegistry() = default;

InspectorRegistry::~InspectorRegistry() = default;

void InspectorRegistry::AddDrawerForKey(std::string_view key, std::unique_ptr<IPropertyDrawer> drawer)
{
    const bool isNew = m_keyDrawers.emplace(key, std::move(drawer)).second;
    REALITY_ASSERT_MSG(isNew, "There is a drawer for that key already");
}

void InspectorRegistry::AddDrawerForType(std::string_view type, std::unique_ptr<IPropertyDrawer> drawer)
{
    const bool isNew = m_typeDrawers.emplace(type, std::move(drawer)).second;
    REALITY_ASSERT_MSG(isNew, "There is a drawer for that type already");
}

void InspectorRegistry::AddInspector(std::string_view component, std::unique_ptr<IComponentInspector> inspector)
{
    m_inspectors.insert_or_assign(std::string(component), std::move(inspector));
}

void InspectorRegistry::SetIcon(std::string_view component, editorui::Icon icon)
{
    m_icons.insert_or_assign(std::string(component), icon);
}

IPropertyDrawer* InspectorRegistry::FindDrawer(const PropertyDescription& description) const
{
    if (!description)
    {
        return nullptr;
    }
    for (const auto& [key, drawer] : m_keyDrawers)
    {
        const auto found = description.m_metadata->find(key);
        // A flag that is off is as if it were not there.
        if (found != description.m_metadata->end() && found->second != core::MetadataValue(false))
        {
            return drawer.get();
        }
    }
    const auto found = m_typeDrawers.find(description.m_type->m_name);
    return found != m_typeDrawers.end() ? found->second.get() : nullptr;
}

IComponentInspector* InspectorRegistry::FindInspector(std::string_view component) const
{
    const auto found = m_inspectors.find(component);
    return found != m_inspectors.end() ? found->second.get() : nullptr;
}

editorui::Icon InspectorRegistry::GetIcon(std::string_view component) const noexcept
{
    const auto found = m_icons.find(component);
    return found != m_icons.end() ? found->second : editorui::Icon::Package;
}

} // namespace reality::editor
