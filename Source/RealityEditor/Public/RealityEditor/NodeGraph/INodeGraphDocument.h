#pragma once

#include <RealityCore/NodeGraph/AnnotatedGraph.h>
#include <RealityCore/NodeGraph/NodeId.h>

#include <any>
#include <span>
#include <string>

namespace reality::core
{
struct GraphNode;
struct NodeType;
}

namespace reality::editor
{

// What the node editor edits: a graph inside of some asset. The canvas knows neither materials nor scripts, only this.
//
// Every change goes between BeginEdit and CommitEdit, and is one step of undo, however many frames it takes, as a drag. The
// values of the nodes are the exception: PropertyEditSession changes them through NodePropertySource.
//
// Undo and redo are of the document, and may change the graph between two frames: whoever keeps ids checks them again.
//
// Ownership: whoever has the asset. Threads: the Game Thread.
class INodeGraphDocument
{
public:
    virtual ~INodeGraphDocument() = default;

    INodeGraphDocument(const INodeGraphDocument&) = delete;
    INodeGraphDocument& operator=(const INodeGraphDocument&) = delete;

    virtual const core::AnnotatedGraph& GetContent() const noexcept = 0;

    // Opens a step, with none open (asserted), finishing the edit of a value if there is one, and gives the graph to be changed. The reference is valid until it is closed.
    // label: for the menu, "Undo Connect".
    virtual core::AnnotatedGraph& BeginEdit(std::string label) = 0;
    virtual void CommitEdit() = 0;
    virtual void CancelEdit() = 0; // The graph is as before BeginEdit.
    virtual bool IsEditing() const noexcept = 0;

    // Such as the output of a material, which must be exactly one: it can be neither added, copied nor removed.
    virtual bool IsUnique(const core::NodeType& type) const noexcept = 0;

    // A short text under the title of a node that says what it is about, such as the parameter that it reads. May be empty.
    virtual std::string GetSubtitle(core::NodeId node) const = 0;

    // What nodes name in the document and is not in them, such as the default value of a parameter: it travels with them
    // through the clipboard. PasteData is called inside of the step of the paste, and ignores what it does not know.
    virtual std::any CopyData(std::span<const core::GraphNode> nodes) const
    {
        static_cast<void>(nodes);
        return {};
    }
    virtual void PasteData(const std::any& data) { static_cast<void>(data); }

protected:
    INodeGraphDocument() = default;
};

} // namespace reality::editor
