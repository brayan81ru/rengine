#pragma once

#include <cstddef>
#include <string>
#include <string_view>

namespace reality::engine
{

// The line that is being written, with its cursor. Without selection.
//
// Ownership: Console. Threads: the Game Thread.
class ConsoleEditor
{
public:
    static constexpr std::size_t kMaxCharacters = 1024;

    // Writes at the cursor. Control characters, and what does not fit, are ignored.
    void Insert(std::u32string_view text);

    void EraseBefore() noexcept; // Backspace.
    void EraseAfter() noexcept; // Delete.

    void MoveLeft() noexcept;
    void MoveRight() noexcept;
    void MoveToStart() noexcept;
    void MoveToEnd() noexcept;

    // UTF-8. Replaces everything, with the cursor at the end.
    void SetText(std::string_view text);
    void Clear() noexcept;

    // UTF-8.
    std::string GetText() const;
    std::string GetTextBeforeCursor() const;

private:
    std::u32string m_text; // By code points, so that the cursor never stops inside of one.
    std::size_t m_cursor = 0; // In [0, m_text.size()].
};

} // namespace reality::engine
