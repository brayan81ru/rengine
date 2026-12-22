#pragma once

#include <RealityEditorUI/Widgets/EditResult.h>
#include <RealityEditorUI/Widgets/NumericFieldDesc.h>

namespace reality::editorui
{

// A number: drag to change it, click to type it. The text is aligned to the left. With a soft range it also has a slider,
// which gives way to the number when there is not enough width for both.
//
// Common to all the fields:
// - id: the one of Dear ImGui, unique in the window ("##Mass"). It is not a label: rows draw their own. Not null.
// - The width is the one of Dear ImGui (SetNextItemWidth, PushItemWidth).
// - isMixed: the objects selected have different values. The field shows a dash instead of value, until it is edited; the
//   edit starts from value, so give the one of the active object.
// - They need an EditorTheme. Threads: the Game Thread, during a frame of Dear ImGui.
//
// Values that are not finite are shown and may be replaced, but cannot be typed.
template <NumericValue T>
EditResult NumericField(const char* id, T& value, const NumericFieldDesc<T>& desc = {}, bool isMixed = false);

} // namespace reality::editorui
