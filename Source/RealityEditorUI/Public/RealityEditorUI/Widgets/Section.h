#pragma once

#include <RealityEditorUI/Icons/Icon.h>

namespace reality::editorui
{

// The header of a group that folds. true while it is open: draw then its content. There is nothing to end. Dear ImGui
// remembers whether it is open by label, which is also the id.
// Threads: the Game Thread, during a frame of Dear ImGui.
bool SectionHeader(const char* label, Icon icon = Icon::None, bool isOpenByDefault = true);

} // namespace reality::editorui
