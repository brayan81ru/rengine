#pragma once

#include <RealityEditorUI/Widgets/EditResult.h>

#include <cstddef>
#include <optional>
#include <span>

namespace reality::editorui
{

// One of a list. Each choice is a whole edit; choosing again the current one is none, except from isMixed.
//
// items: UTF-8, not null; only read during the call. Two may have the same text.
// selected: std::nullopt, or outside of items, is shown as unknown and is not changed by drawing it: a value of an enum
// that no longer exists is not lost. See NumericField for id, isMixed and the threads.
EditResult ComboField(const char* id, std::optional<std::size_t>& selected, std::span<const char* const> items,
                      bool isMixed = false);

} // namespace reality::editorui
