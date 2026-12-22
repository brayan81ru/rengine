#include <Shader/DependencyFile.h>

#include <algorithm>
#include <cstddef>

namespace reality::cooker
{

namespace
{

void AppendEscaped(std::string& out, std::string_view path)
{
    for (const char c : path)
    {
        if (c == ' ' || c == '#')
        {
            out += '\\';
        }
        else if (c == '$')
        {
            out += '$';
        }
        out += c;
    }
}

} // namespace

std::vector<std::string> DependencyFile::ParseDxc(std::string_view text)
{
    std::vector<std::string> files;
    bool isFirst = true;
    while (!text.empty())
    {
        const std::size_t end = std::min(text.find('\n'), text.size());
        std::string_view line = text.substr(0, end);
        text.remove_prefix(std::min(end + 1, text.size()));
        if (line.ends_with('\r'))
        {
            line.remove_suffix(1);
        }
        if (line.ends_with(" \\"))
        {
            line.remove_suffix(2);
        }
        if (isFirst)
        {
            const std::size_t colon = line.find(": ");
            if (colon == std::string_view::npos)
            {
                return {};
            }
            line.remove_prefix(colon + 2);
            isFirst = false;
        }
        else if (line.starts_with(' '))
        {
            line.remove_prefix(1);
        }
        if (!line.empty())
        {
            files.emplace_back(line);
        }
    }
    return files;
}

std::string DependencyFile::Format(std::string_view target, const std::vector<std::string>& dependencies)
{
    std::string text;
    AppendEscaped(text, target);
    text += ':';
    for (const std::string& dependency : dependencies)
    {
        text += " \\\n ";
        AppendEscaped(text, dependency);
    }
    text += '\n';
    return text;
}

} // namespace reality::cooker
