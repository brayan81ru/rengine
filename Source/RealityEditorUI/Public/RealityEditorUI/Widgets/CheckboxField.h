#pragma once

#include <RealityEditorUI/Widgets/EditResult.h>

namespace reality::editorui
{

// Each click is a whole edit. From isMixed, the first click gives true. See NumericField for id, isMixed and the threads.
EditResult CheckboxField(const char* id, bool& value, bool isMixed = false);

} // namespace reality::editorui
