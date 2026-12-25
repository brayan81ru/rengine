#pragma once

#include <RealityEditor/Properties/PropertyHandle.h>
#include <RealityEditor/Properties/PropertyWriteResult.h>

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace reality::editorui
{
struct EditResult;
}

namespace reality::editor
{

class UndoHistory;

// The edit in progress of a property: it writes the values as they change, so that the scene shows them, and leaves one step
// of undo at the end, however long the drag was. The way in which fields, drawers and gizmos write.
//
//   const editorui::EditResult result = editorui::NumericField("##Value", *reading.m_value.Get<float>(), desc);
//   session.Apply(handle, result, reading.m_value);
//
// Only one at a time: starting another one finishes it.
//
// Ownership: SceneEditState. The history must outlive it. Threads: the Game Thread.
class PropertyEditSession
{
public:
    explicit PropertyEditSession(UndoHistory& history) noexcept
        : m_history(history)
    {
    }

    PropertyEditSession(const PropertyEditSession&) = delete;
    PropertyEditSession& operator=(const PropertyEditSession&) = delete;

    // The rules of EditResult, for a field that was drawn in this frame. Call it always, also when nothing happened: a field
    // that stops calling it has disappeared. value: what the field left.
    PropertyWriteResult Apply(const PropertyHandle& property, const editorui::EditResult& result,
                              const PropertyValue& value);

    // The same by hand, for whoever gives another value to each object: the angles of a rotation, the gizmo.
    void Begin(const PropertyHandle& property, std::string label = {}); // Empty: "Edit" and the name of the property.
    PropertyWriteResult Set(PropertyObject object, const PropertyValue& value,
                            std::uint8_t components = 0xFF); // Of an object of the handle, with it open (asserted).
    void KeepAlive() noexcept { m_isAlive = true; } // In every frame in which nothing is set.
    void Finish(); // One step, with the objects that changed. None if none did.
    void Cancel(); // The values of the beginning.

    // A whole edit at once, such as a button that resets.
    PropertyWriteResult SetOnce(const PropertyHandle& property, const PropertyValue& value, std::string label = {});

    // Where the steps go, for the commands that are not the edit of a value, such as PropertyOverrideCommand.
    UndoHistory& GetHistory() noexcept { return m_history; }

    bool IsEditing() const noexcept { return m_property.has_value(); }
    bool IsEditing(const PropertyHandle& property) const { return m_property && *m_property == property; }

    // Once per frame, after everything has been drawn: finishes the edit that nobody continued.
    void EndFrame();

private:
    UndoHistory& m_history;
    std::optional<PropertyHandle> m_property;
    std::string m_label;
    std::vector<std::vector<std::byte>> m_before; // Archive of the value of each object.
    bool m_isAlive = false;
};

} // namespace reality::editor
