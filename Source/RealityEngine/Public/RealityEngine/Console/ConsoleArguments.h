#pragma once

#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace reality::engine
{

// A line of the console, already split:
//
//   name first "second one" third
//
// Words are separated by spaces or tabs. One between double quotes may have spaces, with the escapes \" and \\; quotes
// in the middle of a word are characters like any other. There is one command in each line.
struct ConsoleArguments
{
    std::string name; // The first word.
    std::vector<std::string> values; // The others.

    // Everything after the name as it was written, without the spaces at the ends: the value of a CVar of text.
    std::string rest;

    // Empty result if there are quotes without closing, or nothing else than spaces.
    static std::optional<ConsoleArguments> Parse(std::string_view line);
};

} // namespace reality::engine
