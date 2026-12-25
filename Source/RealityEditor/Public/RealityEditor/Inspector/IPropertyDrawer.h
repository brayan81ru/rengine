#pragma once

namespace reality::editor
{

class PropertyHandle;
struct InspectorContext;
struct PropertyDescription;
struct PropertyReading;

// Draws the field of a property and applies what the user does. The label, the reset and the conditions are of
// PropertyTree, which calls it.
//
// The same object draws every property of its kind: what it remembers must be of the one that is being edited.
//
// Ownership: InspectorRegistry. Threads: the Game Thread, during a frame of Dear ImGui.
class IPropertyDrawer
{
public:
    virtual ~IPropertyDrawer() = default;

    IPropertyDrawer(const IPropertyDrawer&) = delete;
    IPropertyDrawer& operator=(const IPropertyDrawer&) = delete;

    // The id "##Value" is free, and the width of the next item is already set. reading: not empty; its value is a copy that
    // may be edited. It writes only through context.session, with Apply or by hand.
    virtual void Draw(const InspectorContext& context, const PropertyHandle& property,
                      const PropertyDescription& description, PropertyReading& reading) = 0;

protected:
    IPropertyDrawer() = default;
};

} // namespace reality::editor
