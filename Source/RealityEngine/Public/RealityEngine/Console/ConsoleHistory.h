#pragma once

#include <cstddef>
#include <deque>
#include <string>
#include <string_view>

namespace reality::engine
{

// The lines that were executed, to use them again with the arrows. In memory only.
//
// Ownership: Console. Threads: the Game Thread.
class ConsoleHistory
{
public:
    // At least 1 (asserted).
    explicit ConsoleHistory(std::size_t maxLines);

    // Ends the navigation. A line equal to the last one is not repeated, and an empty one is not added.
    void Add(std::string_view line);

    // The previous and the next line, from the last one. The first call to GetPrevious keeps draft, what was being
    // written, and GetNext gives it back at the end. The result is valid until the next call. At the ends, the same
    // line as before; with an empty history, the draft.
    std::string_view GetPrevious(std::string_view draft);
    std::string_view GetNext(std::string_view draft);

private:
    std::deque<std::string> m_lines; // Oldest first.
    std::size_t m_maxLines;
    std::size_t m_position = 0; // From the end: 0 is the draft.
    std::string m_draft;
};

} // namespace reality::engine
