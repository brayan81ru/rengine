#include <Output/LogicalPath.h>

#include <RealityCore/Assets/AssetPath.h>

#include <algorithm>

namespace reality::cooker
{

namespace
{

constexpr std::size_t kMaxFileNameLength = 100;

bool IsAllowed(char c) noexcept
{
    return c >= 0x20 && c <= 0x7E && std::string_view("\\:*?\"<>|").find(c) == std::string_view::npos;
}

} // namespace

bool LogicalPath::IsValid(std::string_view path) noexcept
{
    return core::AssetPath::IsValid(path);
}

std::string LogicalPath::ToLower(std::string_view text)
{
    std::string result(text);
    for (char& c : result)
    {
        if (c >= 'A' && c <= 'Z')
        {
            c = static_cast<char>(c - 'A' + 'a');
        }
    }
    return result;
}

std::string LogicalPath::UniqueFileName(std::string_view name, std::size_t index, std::vector<std::string>& used)
{
    std::string base;
    for (const char c : name)
    {
        // One '_' per character, not per byte of UTF-8.
        if ((static_cast<unsigned char>(c) & 0xC0) == 0x80)
        {
            continue;
        }
        base += IsAllowed(c) && c != '/' ? c : '_';
    }
    base.resize(std::min(base.size(), kMaxFileNameLength));
    while (!base.empty() && (base.back() == '.' || base.back() == ' '))
    {
        base.pop_back();
    }
    if (base.empty())
    {
        base = "Material" + std::to_string(index);
    }
    if (core::AssetPath::IsReservedName(base))
    {
        base.insert(0, "_");
    }

    std::string result = base;
    for (int number = 2; std::find(used.begin(), used.end(), ToLower(result)) != used.end(); ++number)
    {
        result = base + "_" + std::to_string(number);
    }
    used.push_back(ToLower(result));
    return result;
}

} // namespace reality::cooker
