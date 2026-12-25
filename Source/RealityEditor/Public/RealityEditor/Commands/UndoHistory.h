#pragma once

#include <RealityEditor/Commands/IEditCommand.h>
#include <RealityEditor/Selection/SelectionState.h>

#include <cstddef>
#include <cstdint>
#include <deque>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace reality::editor
{

class Selection;

// The steps of undo of a document. The commands arrive already done.
//
//   history.Begin("Delete Entities");
//   history.Add(...);                    // As many as needed.
//   history.Commit();
//
// Each step also has the selection of before and after. A step without commands is not kept.
//
// CVar sys.Editor.Undo.MaxMemory: MiB of all the steps, read by Commit. The oldest ones are forgotten, but the last one
// always stays. Defaults to 256.
//
// Ownership: whoever has the document. What the commands use must outlive it. Threads: the Game Thread.
class UndoHistory
{
public:
    // selection: null in the documents that have none.
    explicit UndoHistory(Selection* selection = nullptr) noexcept
        : m_selection(selection)
    {
    }

    UndoHistory(const UndoHistory&) = delete;
    UndoHistory& operator=(const UndoHistory&) = delete;

    // Opens a step. Only one at a time (asserted). label: for the menu, "Undo Delete Entities".
    void Begin(std::string label);
    void Add(std::unique_ptr<IEditCommand> command); // With a step open (asserted).
    void Commit(); // Forgets what could be done again.
    void Cancel(); // Undoes what was added, the last one first, and the selection.

    // Begin, Add and Commit.
    void Push(std::string label, std::unique_ptr<IEditCommand> command);

    bool IsOpen() const noexcept { return m_open.has_value(); }

    // false, and nothing happens, if there is nothing or a step is open.
    bool Undo();
    bool Redo();
    bool CanUndo() const noexcept { return !m_open && m_position > 0; }
    bool CanRedo() const noexcept { return !m_open && m_position < m_steps.size(); }

    // Of the step that Undo and Redo would use. Empty if there is none.
    std::string_view GetUndoLabel() const noexcept;
    std::string_view GetRedoLabel() const noexcept;

    void Clear(); // The document is another one, without changes.

    // Whether the document is not as in the last MarkSaved or Clear. Undoing up to there makes it false again.
    void MarkSaved() noexcept { m_savedState = GetStateId(); }
    bool IsModified() const noexcept { return GetStateId() != m_savedState; }

    // No state is the saved one, such as in a recovered document, until the next MarkSaved.
    void MarkUnsaved() noexcept { m_savedState = kNoState; }

    // Of the state of the document: equal means the same content. For the recovery copy and for caches.
    std::uint64_t GetStateId() const noexcept;

    std::size_t GetByteSize() const noexcept;

private:
    struct Step
    {
        std::string label{};
        std::vector<std::unique_ptr<IEditCommand>> commands{};
        SelectionState before{};
        SelectionState after{};
        std::uint64_t stateId = 0; // Of the document after it. Never repeated.
    };

    static constexpr std::uint64_t kNoState = 0xFFFF'FFFF'FFFF'FFFF;

    Selection* m_selection;
    std::deque<Step> m_steps;
    std::size_t m_position = 0; // Steps that are done.
    std::optional<Step> m_open;
    std::uint64_t m_baseState = 0; // The one before m_steps.front().
    std::uint64_t m_savedState = 0;
    std::uint64_t m_lastState = 0; // Given to a step.
};

} // namespace reality::editor
