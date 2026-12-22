#include <RealityEngine/Console/ConsoleArguments.h>

#include <cstddef>
#include <utility>

namespace reality::engine
{
namespace
{

bool IsSpace(char character) noexcept
{
    return character == ' ' || character == '\t';
}

} // namespace

std::optional<ConsoleArguments> ConsoleArguments::Parse(std::string_view line)
{
    ConsoleArguments result;
    bool hasName = false;
    std::size_t i = 0;
    while (true)
    {
        while (i < line.size() && IsSpace(line[i]))
        {
            ++i;
        }
        if (i == line.size())
        {
            break;
        }

        std::string word;
        if (line[i] == '"')
        {
            bool isClosed = false;
            for (++i; i < line.size() && !isClosed; ++i)
            {
                if (line[i] == '"')
                {
                    isClosed = true;
                    continue;
                }
                if (line[i] == '\\' && i + 1 < line.size() && (line[i + 1] == '"' || line[i + 1] == '\\'))
                {
                    ++i;
                }
                word += line[i];
            }
            if (!isClosed)
            {
                return std::nullopt;
            }
        }
        // What follows a closing quote without a space is part of the same word.
        while (i < line.size() && !IsSpace(line[i]))
        {
            word += line[i++];
        }

        if (!hasName)
        {
            hasName = true;
            result.name = std::move(word);
            std::size_t start = i;
            std::size_t end = line.size();
            while (start < end && IsSpace(line[start]))
            {
                ++start;
            }
            while (end > start && IsSpace(line[end - 1]))
            {
                --end;
            }
            result.rest = line.substr(start, end - start);
        }
        else
        {
            result.values.push_back(std::move(word));
        }
    }
    if (!hasName)
    {
        return std::nullopt;
    }
    return result;
}

} // namespace reality::engine
