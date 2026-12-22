#pragma once

#include <string>
#include <string_view>

namespace reality::editorui
{

// The text of a filter, with a magnifying glass and a button that clears it. true when query changes. It is not data, so
// it has no edits to undo. Escape clears it. See NumericField for id and the threads.
bool SearchField(const char* id, std::string& query, const char* hint = "Search...");

// Whether text has query inside. Only the letters of ASCII ignore the case. An empty query matches everything.
bool MatchesSearch(std::string_view text, std::string_view query) noexcept;

} // namespace reality::editorui
