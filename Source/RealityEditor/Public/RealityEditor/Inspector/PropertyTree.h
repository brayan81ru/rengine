#pragma once

#include <string_view>

namespace reality::editor
{

class PropertyHandle;
struct InspectorContext;

// The automatic inspector: a row for each property of a struct, with its metadata and nothing written by hand.
//
// - Order, name, tooltip, limits, unit, conditions: those of core::PropertyMetadata.
// - The field: the drawer of InspectorRegistry; otherwise, the one of the TypeKind (the fields of RealityEditorUI, and
//   ComboField for an Enum). A Struct is a branch with its properties.
// - An Array is a branch with an element per row and buttons to add, remove and move. It is written whole, as one value. With
//   several objects whose arrays differ, only that is said.
// - Reset gives the default value, in one step of undo.
//
// Stateless: Dear ImGui remembers what is open. Threads: the Game Thread, during a frame of Dear ImGui.
class PropertyTree
{
public:
    PropertyTree() = delete;

    // The properties of the struct that property is. Returns how many rows passed the filter.
    static int Draw(const InspectorContext& context, const PropertyHandle& property);

    // A single property, with its row. For an IComponentInspector. The same result, 0 or more.
    static int DrawProperty(const InspectorContext& context, const PropertyHandle& property);

    // Whether something inside has the text in its name, ignoring the case. An empty filter matches everything.
    static bool Matches(const PropertyHandle& property, std::string_view filter);
};

} // namespace reality::editor
