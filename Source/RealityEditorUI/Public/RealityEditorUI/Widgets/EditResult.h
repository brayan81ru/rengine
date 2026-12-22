#pragma once

#include <cstdint>

namespace reality::editorui
{

// What a field did in this frame. An edit goes from when the user takes the field (starts to drag, or to type) until he
// leaves it, and is one step of undo. Edits of a single click, such as those of CheckboxField and ComboField, give
// started, changed and finished in the same frame.
//
// Process it in this order, where "open" is whether the caller has an edit of this field in progress:
//   1. If open: apply changed; then close on finished, or restore on cancelled.
//   2. If started: open one. If it was not open in 1, apply changed and close on finished as well.
// A field of several numbers can thus finish one and start the next in the same frame, when the user presses Tab.
//
// If the field stops being drawn during an edit (another selection, a closed panel), nothing reports its end: whoever
// opened it must close it.
struct EditResult
{
    bool started = false;

    // The parameter has a new value. Never together with cancelled.
    bool changed = false;
    bool finished = false; // Also when nothing changed: an edit without changes is not a step of undo.

    // Escape. The caller puts back the value that it had at started, of each object if there were several. What the field
    // leaves in the parameter is not specified.
    bool cancelled = false;

    // Bit i: component i of the parameter changed. 1 in the fields of one value. Not 0 if and only if changed. With
    // several objects selected, only these are written to each one.
    std::uint8_t changedComponents = 0;
};

} // namespace reality::editorui
