#pragma once

#include <RealityEditorUI/Widgets/EditResult.h>

#include <string>

namespace reality::editorui
{

// Text in UTF-8 without a limit of length: it is never cut. The string must not have null characters inside; Dear ImGui
// would end the text at the first one.
//
// changed is given with every key, and finished when the field loses the focus, or with Enter in TextField.
// hint: shown while it is empty; may be nullptr. See NumericField for id, isMixed and the threads.
EditResult TextField(const char* id, std::string& value, const char* hint = nullptr, bool isMixed = false);

// Several lines: Enter adds one, Ctrl+Enter finishes. The width is the one of the fields. visibleLines: at least 1.
EditResult TextAreaField(const char* id, std::string& value, int visibleLines = 4, bool isMixed = false);

} // namespace reality::editorui
