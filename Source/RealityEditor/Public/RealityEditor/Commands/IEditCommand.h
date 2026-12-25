#pragma once

#include <cstddef>

namespace reality::editor
{

// A change that can be undone and done again. It keeps only the data of the change, with ids: never a pointer nor an Entity.
//
// UndoHistory calls Undo and Redo alternately, starting with Undo, and always with the document as the previous call left
// it. So they cannot fail; if they find something else, they assert and do what they can.
//
// Ownership: UndoHistory. Threads: the Game Thread.
class IEditCommand
{
public:
    virtual ~IEditCommand() = default;

    IEditCommand(const IEditCommand&) = delete;
    IEditCommand& operator=(const IEditCommand&) = delete;

    virtual void Undo() = 0;
    virtual void Redo() = 0;

    // An estimate of its memory. It may change with Undo and Redo.
    virtual std::size_t GetByteSize() const noexcept = 0;

protected:
    IEditCommand() = default;
};

} // namespace reality::editor
