#pragma once

#include <RealityEditorUI/Icons/Icon.h>

#include <functional>
#include <map>
#include <memory>
#include <string>
#include <string_view>

namespace reality::editor
{

class IComponentInspector;
class IPropertyDrawer;
struct PropertyDescription;

// How each thing is inspected. Everything registered in the reflection already works without being here: this only adds
// drawers for special values, and inspectors for the components that need one.
//
// Ownership: the application. Threads: the Game Thread. The registration ends before the first frame.
class InspectorRegistry
{
public:
    InspectorRegistry();
    ~InspectorRegistry();

    InspectorRegistry(const InspectorRegistry&) = delete;
    InspectorRegistry& operator=(const InspectorRegistry&) = delete;

    // For the properties that have that key of core::PropertyMetadata, or that are of that type (TypeInfo::m_name). One of
    // each (asserted).
    void AddDrawerForKey(std::string_view key, std::unique_ptr<IPropertyDrawer> drawer);
    void AddDrawerForType(std::string_view type, std::unique_ptr<IPropertyDrawer> drawer);

    // component: ComponentType::m_name.
    void AddInspector(std::string_view component, std::unique_ptr<IComponentInspector> inspector);
    void SetIcon(std::string_view component, editorui::Icon icon);

    // By key, in alphabetical order, then by type. nullptr: the field of the kind of the type, see PropertyTree.
    IPropertyDrawer* FindDrawer(const PropertyDescription& description) const;
    IComponentInspector* FindInspector(std::string_view component) const; // nullptr: PropertyTree.
    editorui::Icon GetIcon(std::string_view component) const noexcept; // Icon::Package if it has none.

private:
    template <class T>
    using ByName = std::map<std::string, T, std::less<>>;

    ByName<std::unique_ptr<IPropertyDrawer>> m_keyDrawers;
    ByName<std::unique_ptr<IPropertyDrawer>> m_typeDrawers;
    ByName<std::unique_ptr<IComponentInspector>> m_inspectors;
    ByName<editorui::Icon> m_icons;
};

} // namespace reality::editor
