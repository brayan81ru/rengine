#include <RealityCore/Platform/Paths.h>

#include <RealityCore/Platform/Utf8.h>

#include <system_error>

namespace reality::core
{

std::optional<std::filesystem::path> Paths::FromUtf8(std::string_view utf8)
{
    if (utf8.find('\0') != std::string_view::npos || !Utf8::IsValid(utf8))
    {
        return std::nullopt;
    }
    return std::filesystem::path(std::u8string(utf8.begin(), utf8.end()));
}

std::optional<std::string> Paths::ToUtf8(const std::filesystem::path& path)
{
    try
    {
        const std::u8string text = path.generic_u8string();
        std::string result(text.begin(), text.end());
        // POSIX names are arbitrary bytes, which the standard library passes through.
        if (!Utf8::IsValid(result))
        {
            return std::nullopt;
        }
        return result;
    }
    catch (const std::system_error&)
    {
        return std::nullopt; // Windows: unpaired surrogates.
    }
}

} // namespace reality::core
