#pragma once

namespace reality::editor
{

class PropertyHandle;
struct InspectorContext;

// The content of the section of a type of component, when the metadata are not enough: buttons, previews, another order.
// It normally draws its own part and leaves the rest to PropertyTree.
//
// It has no other way to write than context.session.
//
// Ownership: InspectorRegistry. Threads: the Game Thread, during a frame of Dear ImGui.
class IComponentInspector
{
public:
    virtual ~IComponentInspector() = default;

    IComponentInspector(const IComponentInspector&) = delete;
    IComponentInspector& operator=(const IComponentInspector&) = delete;

    // component: the whole component, in every selected entity.
    virtual void Draw(const InspectorContext& context, const PropertyHandle& component) = 0;

protected:
    IComponentInspector() = default;
};

} // namespace reality::editor
