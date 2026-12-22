#include <RealityCore/Assets/AssetPath.h>

#include <algorithm>
#include <array>
#include <cstddef>

namespace reality::core
{
namespace
{

bool IsAllowed(char c) noexcept
{
    return c >= 0x20 && c <= 0x7E && std::string_view("\\:*?\"<>|").find(c) == std::string_view::npos;
}

} // namespace

bool AssetPath::IsValid(std::string_view path) noexcept
{
    std::size_t start = 0;
    while (true)
    {
        const std::size_t end = std::min(path.find('/', start), path.size());
        const std::string_view component = path.substr(start, end - start);
        // Also rejects "." and "..", which end with a dot.
        if (component.empty() || component.back() == '.' || component.back() == ' ' ||
            !std::all_of(component.begin(), component.end(), IsAllowed) || IsReservedName(component))
        {
            return false;
        }
        if (end == path.size())
        {
            return true;
        }
        start = end + 1;
    }
}

bool AssetPath::IsReservedName(std::string_view component) noexcept
{
    std::string_view base = component.substr(0, component.find('.'));
    while (!base.empty() && base.back() == ' ')
    {
        base.remove_suffix(1);
    }
    if (base.size() < 3 || base.size() > 4)
    {
        return false;
    }
    std::array<char, 4> lower{};
    for (std::size_t i = 0; i < base.size(); ++i)
    {
        const char c = base[i];
        lower[i] = c >= 'A' && c <= 'Z' ? static_cast<char>(c - 'A' + 'a') : c;
    }
    const std::string_view name(lower.data(), base.size());
    if (name.size() == 3)
    {
        return name == "con" || name == "prn" || name == "aux" || name == "nul";
    }
    return (name.starts_with("com") || name.starts_with("lpt")) && name[3] >= '1' && name[3] <= '9';
}

} // namespace reality::core
