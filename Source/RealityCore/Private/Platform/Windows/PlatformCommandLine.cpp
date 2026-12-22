#include <RealityCore/Platform/PlatformCommandLine.h>

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>

#include <shellapi.h>

#include <memory>

namespace reality::core
{
namespace
{

// Empty for text with unpaired surrogates.
std::string ToUtf8(const wchar_t* text)
{
    // The lengths include the terminator.
    const int size = WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, text, -1, nullptr, 0, nullptr, nullptr);
    if (size <= 1)
    {
        return {};
    }
    std::string result(static_cast<std::size_t>(size), '\0');
    if (WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, text, -1, result.data(), size, nullptr, nullptr) != size)
    {
        return {};
    }
    result.pop_back();
    return result;
}

} // namespace

std::optional<std::vector<std::string>> PlatformCommandLine::GetArguments()
{
    int count = 0;
    const std::unique_ptr<LPWSTR, decltype(&LocalFree)> arguments(CommandLineToArgvW(GetCommandLineW(), &count),
                                                                  &LocalFree);
    if (!arguments)
    {
        return std::nullopt;
    }
    std::vector<std::string> result;
    for (int i = 1; i < count; ++i) // The first one is the program name.
    {
        result.push_back(ToUtf8(arguments.get()[i]));
    }
    return result;
}

} // namespace reality::core
