#pragma once

namespace reality::editorui
{

// A row of an inspector, as in the previous editor: the label at the left, with its tooltip; the field, which the caller
// draws with the rest of the width; and, if the value is not the default one, a button that resets it.
//
//   PropertyRow row({.label = "Range", .tooltip = "...", .isModified = true});
//   NumericField("##Value", value, desc);
//   if (row.End()) { ... }                     // Reset was pressed.
//
// The label is also the id of what is inside. The width of the column of the labels follows the metrics of the theme.
//
// Lifetime: the row; it cannot contain another one. Threads: the Game Thread, during a frame of Dear ImGui.
class PropertyRow
{
public:
    struct Desc
    {
        const char* label = ""; // UTF-8.
        const char* tooltip = nullptr;
        int depth = 0; // Indentation, for the properties of a struct or of an array.
        bool isModified = false;
        bool isEnabled = true; // Otherwise the field is disabled and there is no reset.
    };

    explicit PropertyRow(const Desc& desc);
    ~PropertyRow(); // Calls End if nobody did.

    PropertyRow(const PropertyRow&) = delete;
    PropertyRow& operator=(const PropertyRow&) = delete;

    // true if reset was pressed. Only the first call does something.
    bool End();

private:
    float m_resetX = 0.0f; // Coordinates of the window.
    bool m_isModified;
    bool m_isEnabled;
    bool m_isOpen = true;
};

} // namespace reality::editorui
