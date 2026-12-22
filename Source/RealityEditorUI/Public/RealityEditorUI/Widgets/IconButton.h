#pragma once

#include <RealityEditorUI/Icons/Icon.h>
#include <RealityEditorUI/Widgets/Button.h>

namespace reality::editorui
{

// Buttons with an icon, for toolbars and rows. true when pressed.
//
// tooltip: UTF-8, also shown while disabled. An icon alone must have one; with a label it may be nullptr.
// isActive: a toggle that is on. The caller changes its state.
// Threads: the Game Thread, during a frame of Dear ImGui.

// A square. size 0: the height of a field.
bool IconButton(const char* id, Icon icon, const char* tooltip, bool isActive = false, float size = 0.0f);

// label is not the id. Of style, isActive only changes Normal.
bool IconTextButton(const char* id, Icon icon, const char* label, const char* tooltip = nullptr, bool isActive = false,
                    ButtonStyle style = ButtonStyle::Normal);

} // namespace reality::editorui
