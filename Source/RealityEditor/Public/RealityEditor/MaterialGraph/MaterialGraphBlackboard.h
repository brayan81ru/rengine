#pragma once

#include <string>

namespace reality::editor
{

class MaterialGraphDocument;
struct InspectorContext;

// The public parameters and textures of a graph, in the details of its tab: add, rename, reorder by dragging and remove, and,
// of the open one, its value, its limits and how an instance shows it. The textures use AssetPicker, with its buttons and
// with drag and drop. Dragging a row to the canvas adds a node that reads it.
//
// Ownership: MaterialGraphEditor. Threads: the Game Thread, during a frame of Dear ImGui.
class MaterialGraphBlackboard
{
public:
    // The type of the payload of Dear ImGui, whose content is the name of the parameter or texture.
    static constexpr const char* kPayload = "RealityGraphParameter";

    void Draw(MaterialGraphDocument& document, const InspectorContext& context);

private:
    std::string m_open; // The one whose fields are shown.
    std::string m_renaming; // The one whose name is a field.
    std::string m_newName;
};

} // namespace reality::editor
