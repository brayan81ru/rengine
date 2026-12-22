#include <Texture/TextureReference.h>

#include <algorithm>
#include <vector>

namespace reality::cooker
{

namespace
{

int HexDigit(char c) noexcept
{
    if (c >= '0' && c <= '9')
    {
        return c - '0';
    }
    const char lower = static_cast<char>(c | 0x20);
    return lower >= 'a' && lower <= 'f' ? lower - 'a' + 10 : -1;
}

std::string PercentDecode(std::string_view text)
{
    std::string result;
    for (std::size_t i = 0; i < text.size(); ++i)
    {
        if (text[i] == '%' && i + 2 < text.size() && HexDigit(text[i + 1]) >= 0 && HexDigit(text[i + 2]) >= 0)
        {
            result += static_cast<char>(HexDigit(text[i + 1]) * 16 + HexDigit(text[i + 2]));
            i += 2;
        }
        else
        {
            result += text[i];
        }
    }
    return result;
}

} // namespace

std::optional<std::string> TextureReference::Resolve(std::string_view modelPath, std::string_view reference, bool isUri)
{
    std::string path = isUri ? PercentDecode(reference) : std::string(reference);
    std::replace(path.begin(), path.end(), '\\', '/');
    // Absolute, or with a drive or a scheme.
    if (path.empty() || path.front() == '/' || path.find(':') != std::string::npos ||
        path.find('\0') != std::string::npos)
    {
        return std::nullopt;
    }

    const std::size_t slash = modelPath.find_last_of('/');
    if (slash != std::string_view::npos)
    {
        path.insert(0, std::string(modelPath.substr(0, slash + 1)));
    }
    std::vector<std::string_view> components;
    const std::string_view whole = path;
    for (std::size_t start = 0; start <= whole.size();)
    {
        const std::size_t end = std::min(whole.find('/', start), whole.size());
        const std::string_view component = whole.substr(start, end - start);
        if (component == "..")
        {
            if (components.empty())
            {
                return std::nullopt;
            }
            components.pop_back();
        }
        else if (!component.empty() && component != ".")
        {
            components.push_back(component);
        }
        start = end + 1;
    }
    std::string result;
    for (const std::string_view component : components)
    {
        result += (result.empty() ? "" : "/") + std::string(component);
    }
    return result;
}

} // namespace reality::cooker
