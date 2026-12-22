#pragma once

#include <string>
#include <string_view>

namespace reality::core
{

// The clipboard of the system, only for text. The window system implements it; tests use one in memory.
//
// Threads: the one that owns the window system (the Game Thread, which is the main one).
class IClipboard
{
public:
    virtual ~IClipboard() = default;

    // UTF-8. Empty if there is nothing, it is not text, or it cannot be read.
    virtual std::string GetText() = 0;

    // UTF-8, without null characters inside: the text ends at the first one. Failures are logged and not reported.
    virtual void SetText(std::string_view text) = 0;
};

} // namespace reality::core
