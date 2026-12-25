#pragma once

#include <string>

namespace reality::editor
{

class IEditedScene;
class InspectorRegistry;
class Selection;

// The list to add a component: every one of engine::ComponentRegistry that some selected entity does not have, by its
// Category, with a search. NameComponent is not in it: every entity can have a name.
//
// Threads: the Game Thread, inside of a popup of Dear ImGui.
class AddComponentMenu
{
public:
    // The type that was chosen in this frame (ComponentType::m_name), usually empty. It adds nothing by itself.
    std::string Draw(IEditedScene& scene, const Selection& selection, const InspectorRegistry& registry);

private:
    std::string m_search;
};

} // namespace reality::editor
